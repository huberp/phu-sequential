"""Hybrid retrieval: FTS5 (BM25) + vector cosine, RRF fusion, optional graph expansion."""

from __future__ import annotations

import numpy as np

from .store import Store

RRF_K = 60
EXPAND_SCORE_FACTOR = 0.5


def _cosine_scores(query_vec: np.ndarray, mat: np.ndarray, ids: list[int]) -> dict[int, float]:
    if mat.shape[0] == 0:
        return {}
    sims = mat @ query_vec
    return dict(zip(ids, sims.tolist()))


def _rrl_fuse(rankings: list[list[int]]) -> dict[int, float]:
    scores: dict[int, float] = {}
    for ranking in rankings:
        for rank, chunk_id in enumerate(ranking):
            scores[chunk_id] = scores.get(chunk_id, 0.0) + 1.0 / (RRF_K + rank + 1)
    return scores


class Searcher:
    def __init__(self, store: Store, embedder):
        self.store = store
        self.embedder = embedder

    def search(self, query: str, k: int = 10, expand: bool = True) -> list[dict]:
        fts_hits = self.store.search_fts(query, k * 4)
        fts_ranking = [chunk_id for chunk_id, _ in fts_hits]

        query_vec = self.embedder.embed_batch([query])[0]
        mat, ids = self.store.load_vectors()
        cos = _cosine_scores(query_vec, mat, ids)
        vec_ranking = [cid for cid, _ in sorted(cos.items(), key=lambda kv: -kv[1])][: k * 4]

        fused = _rrl_fuse([fts_ranking, vec_ranking])
        ordered = sorted(fused.items(), key=lambda kv: -kv[1])[:k]

        results = []
        seen_symbols: set[str] = set()
        max_score = ordered[0][1] if ordered else 1.0
        for chunk_id, score in ordered:
            chunk = self.store.get_chunk(chunk_id)
            if chunk is None:
                continue
            results.append({
                **chunk,
                "score": round(score / max_score, 4) if max_score > 0 else 0.0,
                "via": None,
            })
            seen_symbols.add(chunk["symbol"])

        if expand:
            extra = []
            for res in results:
                for other, rel in self.store.neighbors(res["symbol"]):
                    for nchunk in self.store.chunks_for_symbol(other):
                        if nchunk["id"] in {r["id"] for r in results} or nchunk["symbol"] in seen_symbols:
                            continue
                        seen_symbols.add(nchunk["symbol"])
                        extra.append({
                            **nchunk,
                            "score": round(res["score"] * EXPAND_SCORE_FACTOR, 4),
                            "via": f"{res['symbol']} --{rel}--> {other}",
                        })
            extra.sort(key=lambda r: -r["score"])
            results.extend(extra[:k])

        results.sort(key=lambda r: -r["score"])
        for r in results:
            r["snippet"] = r.pop("text", "")[:400]
        return results


def search(repo_store: Store, embedder, query: str, k: int = 10, expand: bool = True) -> list[dict]:
    return Searcher(repo_store, embedder).search(query, k=k, expand=expand)
