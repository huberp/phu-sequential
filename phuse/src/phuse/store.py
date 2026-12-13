"""SQLite store: chunks, FTS5 full-text index, embeddings, relationship edges."""

from __future__ import annotations

import json
import sqlite3
from pathlib import Path

import numpy as np

SCHEMA = """
CREATE TABLE IF NOT EXISTS files(
    path TEXT PRIMARY KEY,
    sha256 TEXT NOT NULL,
    indexed_at TEXT NOT NULL
);
CREATE TABLE IF NOT EXISTS chunks(
    id INTEGER PRIMARY KEY,
    path TEXT NOT NULL,
    line_start INTEGER NOT NULL,
    line_end INTEGER NOT NULL,
    kind TEXT NOT NULL,
    symbol TEXT NOT NULL,
    context TEXT NOT NULL,
    signature TEXT NOT NULL,
    doc_comment TEXT NOT NULL DEFAULT '',
    text TEXT NOT NULL,
    embed_text TEXT NOT NULL
);
CREATE INDEX IF NOT EXISTS idx_chunks_path ON chunks(path);
CREATE INDEX IF NOT EXISTS idx_chunks_symbol ON chunks(symbol);
CREATE TABLE IF NOT EXISTS embeddings(
    chunk_id INTEGER PRIMARY KEY,
    vec BLOB NOT NULL
);
CREATE TABLE IF NOT EXISTS edges(
    src TEXT NOT NULL,
    dst TEXT NOT NULL,
    rel TEXT NOT NULL,
    path TEXT NOT NULL,
    PRIMARY KEY(src, dst, rel, path)
);
CREATE INDEX IF NOT EXISTS idx_edges_src ON edges(src);
CREATE INDEX IF NOT EXISTS idx_edges_dst ON edges(dst);
CREATE VIRTUAL TABLE IF NOT EXISTS chunks_fts USING fts5(
    symbol, signature, doc_comment, text
);
CREATE TABLE IF NOT EXISTS vocab(word TEXT PRIMARY KEY);
CREATE TABLE IF NOT EXISTS chunk_aliases(
    chunk_id INTEGER NOT NULL,
    alias TEXT NOT NULL,
    PRIMARY KEY(chunk_id, alias)
);
CREATE INDEX IF NOT EXISTS idx_aliases_alias ON chunk_aliases(alias);
"""

_TOKEN_RE = __import__("re").compile(r"[A-Za-z_][A-Za-z0-9_]*")
_PART_RE = __import__("re").compile(r"[A-Z]+(?![a-z])|[A-Za-z][a-z0-9]*")


def _vocab_tokens(text: str) -> set[str]:
    out = set()
    for raw in _TOKEN_RE.findall(text or ""):
        out.add(raw.lower())
        for part in _PART_RE.findall(raw):
            if len(part) >= 3:
                out.add(part.lower())
    return out


class Store:
    def __init__(self, db_path: Path | str):
        self.db_path = Path(db_path)
        self.db_path.parent.mkdir(parents=True, exist_ok=True)
        self.conn = sqlite3.connect(str(self.db_path))
        self.conn.execute("PRAGMA journal_mode=WAL")
        cols = {row[1] for row in self.conn.execute("PRAGMA table_info(edges)").fetchall()}
        if cols and "path" not in cols:
            self.conn.execute("DROP TABLE edges")
        self.conn.executescript(SCHEMA)
        self.conn.commit()

    def close(self):
        self.conn.close()

    def file_hash(self, path: str) -> str | None:
        row = self.conn.execute("SELECT sha256 FROM files WHERE path = ?", (path,)).fetchone()
        return row[0] if row else None

    def all_file_hashes(self) -> dict[str, str]:
        return dict(self.conn.execute("SELECT path, sha256 FROM files").fetchall())

    def known_types(self) -> dict[str, list[str]]:
        rows = self.conn.execute(
            "SELECT DISTINCT symbol FROM chunks WHERE kind IN ('class', 'struct', 'enum')"
        ).fetchall()
        mapping: dict[str, list[str]] = {}
        for (symbol,) in rows:
            mapping.setdefault(symbol, []).append(symbol)
            simple = symbol.split("::")[-1]
            if simple != symbol:
                mapping.setdefault(simple, []).append(symbol)
        return mapping

    def replace_file(self, path: str, sha256: str, indexed_at: str, chunks, vectors, edges):
        cur = self.conn.cursor()
        cur.execute("BEGIN")
        try:
            old = cur.execute("SELECT id FROM chunks WHERE path = ?", (path,)).fetchall()
            for (chunk_id,) in old:
                cur.execute("DELETE FROM chunks_fts WHERE rowid = ?", (chunk_id,))
                cur.execute("DELETE FROM embeddings WHERE chunk_id = ?", (chunk_id,))
                cur.execute("DELETE FROM chunk_aliases WHERE chunk_id = ?", (chunk_id,))
            cur.execute("DELETE FROM chunks WHERE path = ?", (path,))
            cur.execute("DELETE FROM edges WHERE path = ?", (path,))
            cur.execute("DELETE FROM files WHERE path = ?", (path,))
            for chunk, vec in zip(chunks, vectors):
                cur.execute(
                    "INSERT INTO chunks(path, line_start, line_end, kind, symbol, context,"
                    " signature, doc_comment, text, embed_text) VALUES (?,?,?,?,?,?,?,?,?,?)",
                    (
                        chunk.path, chunk.line_start, chunk.line_end, chunk.kind, chunk.symbol,
                        json.dumps(chunk.context), chunk.signature, chunk.doc_comment,
                        chunk.text, chunk.embed_text,
                    ),
                )
                chunk_id = cur.lastrowid
                cur.execute(
                    "INSERT INTO embeddings(chunk_id, vec) VALUES (?, ?)",
                    (chunk_id, np.asarray(vec, dtype=np.float32).tobytes()),
                )
                cur.execute(
                    "INSERT INTO chunks_fts(rowid, symbol, signature, doc_comment, text)"
                    " VALUES (?,?,?,?,?)",
                    (chunk_id, chunk.symbol, chunk.signature, chunk.doc_comment, chunk.text),
                )
                for alias in getattr(chunk, "aliases", []):
                    cur.execute(
                        "INSERT OR IGNORE INTO chunk_aliases(chunk_id, alias) VALUES (?,?)",
                        (chunk_id, alias),
                    )
            for src, dst, rel in edges:
                cur.execute(
                    "INSERT OR IGNORE INTO edges(src, dst, rel, path) VALUES (?,?,?,?)",
                    (src, dst, rel, path),
                )
            cur.execute("INSERT INTO files(path, sha256, indexed_at) VALUES (?,?,?)", (path, sha256, indexed_at))
            cur.execute("COMMIT")
        except Exception:
            cur.execute("ROLLBACK")
            raise

    def delete_file(self, path: str):
        self.replace_file(path, "-", "-", [], [], [])

    def prune_missing(self, present_paths: set[str]):
        rows = self.conn.execute("SELECT path FROM files").fetchall()
        for (path,) in rows:
            if path not in present_paths:
                self.delete_file(path)

    def search_fts(self, query: str, k: int) -> list[tuple[int, float]]:
        terms = [t for t in __import__("re").findall(r"\w+", query) if t]
        if not terms:
            return []
        match = " OR ".join(f'"{t}"*' for t in terms)
        try:
            rows = self.conn.execute(
                "SELECT rowid, bm25(chunks_fts) FROM chunks_fts WHERE chunks_fts MATCH ?"
                " ORDER BY bm25(chunks_fts) LIMIT ?",
                (match, k),
            ).fetchall()
        except Exception:
            return []
        return [(rowid, -rank) for rowid, rank in rows]

    def load_vectors(self) -> tuple[np.ndarray, list[int]]:
        rows = self.conn.execute("SELECT chunk_id, vec FROM embeddings").fetchall()
        if not rows:
            return np.zeros((0, 1), dtype=np.float32), []
        ids = [r[0] for r in rows]
        mat = np.vstack([np.frombuffer(r[1], dtype=np.float32) for r in rows])
        return mat, ids

    def get_chunk(self, chunk_id: int) -> dict | None:
        row = self.conn.execute(
            "SELECT id, path, line_start, line_end, kind, symbol, context, text FROM chunks"
            " WHERE id = ?",
            (chunk_id,),
        ).fetchone()
        if row is None:
            return None
        return {
            "id": row[0], "path": row[1], "line_start": row[2], "line_end": row[3],
            "kind": row[4], "symbol": row[5], "context": json.loads(row[6]), "text": row[7],
        }

    def chunks_for_symbol(self, symbol: str, limit: int = 1) -> list[dict]:
        rows = self.conn.execute(
            "SELECT id FROM chunks WHERE symbol = ? ORDER BY id LIMIT ?", (symbol, limit)
        ).fetchall()
        if not rows:
            rows = self.conn.execute(
                "SELECT chunk_id FROM chunk_aliases WHERE alias = ? ORDER BY chunk_id LIMIT ?",
                (symbol, limit),
            ).fetchall()
        return [self.get_chunk(r[0]) for r in rows]

    def neighbors(self, symbol: str) -> list[tuple[str, str]]:
        simple = symbol.split("::")[-1]
        rows = self.conn.execute(
            "SELECT src, dst, rel FROM edges WHERE src = ? OR dst = ? OR dst = ? OR src = ?",
            (symbol, symbol, simple, simple),
        ).fetchall()
        out = []
        for src, dst, rel in rows:
            other = dst if src == symbol or src == simple else src
            out.append((other, rel))
        return out

    def rebuild_vocab(self) -> int:
        rows = self.conn.execute("SELECT symbol, text FROM chunks").fetchall()
        words: set[str] = set()
        for symbol, text in rows:
            words |= _vocab_tokens(symbol)
            words |= _vocab_tokens(text)
        self.conn.execute("DELETE FROM vocab")
        self.conn.executemany("INSERT OR IGNORE INTO vocab(word) VALUES (?)", ((w,) for w in sorted(words)))
        self.conn.commit()
        return len(words)

    def vocabulary(self) -> set[str]:
        return {r[0] for r in self.conn.execute("SELECT word FROM vocab")}

    def counts(self) -> dict:
        return {
            "files": self.conn.execute("SELECT COUNT(*) FROM files").fetchone()[0],
            "chunks": self.conn.execute("SELECT COUNT(*) FROM chunks").fetchone()[0],
            "edges": self.conn.execute("SELECT COUNT(*) FROM edges").fetchone()[0],
            "vocab": self.conn.execute("SELECT COUNT(*) FROM vocab").fetchone()[0],
        }
