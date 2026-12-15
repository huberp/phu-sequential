"""Incremental repository indexing."""

from __future__ import annotations

import hashlib
from datetime import datetime, timezone
from pathlib import Path

import numpy as np

from .chunker import chunk_source
from .prose import chunk_markdown
from .store import Store

SOURCE_EXTS = {".cpp", ".cc", ".cxx", ".c", ".h", ".hh", ".hpp", ".hxx", ".ipp", ".inl"}
PROSE_TOP_DIRS = {"spec", "docs"}
EXCLUDED_DIRS = {
    ".git", ".github", "build", "builds", "node_modules", ".cache", ".venv",
    "cmake-build-debug", "cmake-build-release", "_deps",
}


def _read_gitignore_excludes(repo: Path) -> set[str]:
    excludes = set()
    gi = repo / ".gitignore"
    if gi.exists():
        for line in gi.read_text(errors="replace").splitlines():
            line = line.strip()
            if not line or line.startswith("#"):
                continue
            excludes.add(line.rstrip("/"))
    return excludes


def is_prose_file(rel_path: str) -> bool:
    parts = Path(rel_path).parts
    return len(parts) >= 2 and parts[0] in PROSE_TOP_DIRS and Path(rel_path).suffix.lower() == ".md"


def collect_files(repo: Path) -> list[Path]:
    gitignore = _read_gitignore_excludes(repo)
    files = []
    for p in repo.rglob("*"):
        if not p.is_file():
            continue
        rel = p.relative_to(repo)
        if any(part in EXCLUDED_DIRS or part in gitignore for part in rel.parts):
            continue
        if p.suffix.lower() in SOURCE_EXTS or is_prose_file(str(rel)):
            files.append(p)
    return sorted(files)


def _sha256(data: bytes) -> str:
    return hashlib.sha256(data).hexdigest()


class Indexer:
    def __init__(self, store: Store, embedder):
        self.store = store
        self.embedder = embedder

    def index(self, repo: Path, full: bool = False, progress=None) -> dict:
        repo = repo.resolve()
        files = collect_files(repo)
        hashes = self.store.all_file_hashes()
        changed = []
        present = set()
        for p in files:
            rel = str(p.relative_to(repo))
            present.add(rel)
            data = p.read_bytes()
            sha = _sha256(data)
            if full or hashes.get(rel) != sha:
                changed.append((rel, sha, data))
        self.store.prune_missing(present)

        parsed = []
        for rel, sha, data in changed:
            if rel.lower().endswith(".md"):
                result = chunk_markdown(rel, data.decode("utf-8", errors="replace"))
            else:
                result = chunk_source(rel, data)
            parsed.append((rel, sha, result))

        type_map = self.store.known_types()
        for rel, sha, result in parsed:
            for chunk in result.chunks:
                if chunk.kind in ("class", "struct", "enum"):
                    simple = chunk.symbol.split("::")[-1]
                    bucket = type_map.setdefault(simple, [])
                    if chunk.symbol not in bucket:
                        bucket.append(chunk.symbol)
            edges = []
            for src, dst, edge_rel in result.edges:
                candidates = type_map.get(dst, [])[:2]
                if candidates:
                    edges.extend((src, c, edge_rel) for c in candidates)
                else:
                    edges.append((src, dst, edge_rel))

            all_texts = [c.embed_text for c in result.chunks]
            vectors = (
                self.embedder.embed_batch(all_texts)
                if all_texts
                else np.zeros((0, self.embedder.dim), dtype=np.float32)
            )
            now = datetime.now(timezone.utc).isoformat()
            self.store.replace_file(rel, sha, now, result.chunks, vectors, edges)
            if progress:
                progress(rel, len(result.chunks))

        self.store.rebuild_vocab()
        return {"changed": len(parsed), "total_files": len(files), **self.store.counts()}


def index_repo(repo: Path, store: Store, embedder, full: bool = False, progress=None) -> dict:
    return Indexer(store, embedder).index(repo, full=full, progress=progress)
