"""Embedding backends: ONNX MiniLM (semantic) and deterministic hashing (fallback/test)."""

from __future__ import annotations

import hashlib
import urllib.request
from pathlib import Path

import numpy as np

MODEL_REPO = "Xenova/all-MiniLM-L6-v2"
MODEL_NAME = "all-MiniLM-L6-v2"
MODEL_FILES = {
    "tokenizer.json": f"https://huggingface.co/{MODEL_REPO}/resolve/main/tokenizer.json",
    "model_quantized.onnx": f"https://huggingface.co/{MODEL_REPO}/resolve/main/onnx/model_quantized.onnx",
}
EMBED_DIM = 384
MAX_SEQ = 256
BATCH = 32


def models_dir() -> Path:
    return Path.home() / ".cache" / "phuse" / "models" / MODEL_NAME


def model_present(model_dir: Path | None = None) -> bool:
    d = model_dir or models_dir()
    return (d / "tokenizer.json").exists() and (d / "model_quantized.onnx").exists()


def download_model(model_dir: Path | None = None) -> Path:
    d = model_dir or models_dir()
    d.mkdir(parents=True, exist_ok=True)
    for name, url in MODEL_FILES.items():
        target = d / name
        if target.exists() and target.stat().st_size > 0:
            continue
        tmp = target.with_suffix(target.suffix + ".part")
        urllib.request.urlretrieve(url, tmp)
        tmp.rename(target)
    return d


class HashEmbedder:
    """Deterministic feature-hashing embedder. Not semantic; used for tests and degraded mode."""

    dim = EMBED_DIM

    def embed_batch(self, texts: list[str]) -> np.ndarray:
        out = np.zeros((len(texts), self.dim), dtype=np.float32)
        for i, text in enumerate(texts):
            for token in text.lower().split():
                for sub in (token, token[:8]):
                    h = int.from_bytes(hashlib.sha1(sub.encode()).digest()[:8], "little")
                    idx = h % self.dim
                    sign = 1.0 if (h >> 63) & 1 == 0 else -1.0
                    out[i, idx] += sign
            norm = np.linalg.norm(out[i])
            if norm > 0:
                out[i] /= norm
        return out


class MiniLmOnnxEmbedder:
    """sentence-transformers/all-MiniLM-L6-v2 via ONNX Runtime, mean pooling, L2-normalized."""

    dim = EMBED_DIM

    def __init__(self, model_dir: Path | None = None):
        from tokenizers import Tokenizer

        d = model_dir or models_dir()
        self.tokenizer = Tokenizer.from_file(str(d / "tokenizer.json"))
        self.tokenizer.enable_truncation(max_length=MAX_SEQ)
        self.tokenizer.enable_padding()
        import onnxruntime as ort

        self.session = ort.InferenceSession(
            str(d / "model_quantized.onnx"), providers=["CPUExecutionProvider"]
        )
        self.input_names = {i.name for i in self.session.get_inputs()}

    def embed_batch(self, texts: list[str]) -> np.ndarray:
        if not texts:
            return np.zeros((0, self.dim), dtype=np.float32)
        out = np.zeros((len(texts), self.dim), dtype=np.float32)
        for start in range(0, len(texts), BATCH):
            batch = texts[start : start + BATCH]
            enc = self.tokenizer.encode_batch(batch)
            ids = np.array([e.ids for e in enc], dtype=np.int64)
            mask = np.array([e.attention_mask for e in enc], dtype=np.int64)
            feeds = {"input_ids": ids, "attention_mask": mask}
            if "token_type_ids" in self.input_names:
                feeds["token_type_ids"] = np.zeros_like(ids)
            hidden = self.session.run(None, feeds)[0]
            mask_f = mask[:, :, None].astype(np.float32)
            summed = (hidden * mask_f).sum(axis=1)
            counts = np.clip(mask_f.sum(axis=1), 1e-9, None)
            pooled = summed / counts
            norms = np.clip(np.linalg.norm(pooled, axis=1, keepdims=True), 1e-9, None)
            out[start : start + len(batch)] = (pooled / norms).astype(np.float32)
        return out


def load_embedder(model_dir: Path | None = None) -> object:
    if model_present(model_dir):
        try:
            return MiniLmOnnxEmbedder(model_dir)
        except Exception:
            pass
    return HashEmbedder()
