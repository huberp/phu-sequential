# phuse — local-only semantic code search (Prototype)

Semantische Suche über eine C++-Codebasis, vollständig lokal: tree-sitter-Chunking,
ONNX-Embeddings (optional), SQLite + FTS5 Hybrid-Retrieval mit Graph-Expansion über
Klassenbeziehungen. CLI für Indexing und Query, Bibliotheksebene (`phuse_core`-API:
`phuse.store`, `phuse.indexer`, `phuse.query`) ohne Netzwerkdienst.

Dieses Verzeichnis ist self-contained: Code, Tests, Spec und Design leben nur hier
(`docs/SPEC.md`, `docs/DESIGN.md`). Es wird nichts auf Repository-Top-Level ergänzt
und keine Plugin-Spec/Architektur-Doku (`spec/`, `docs/`) angefasst.

## Installation

```bash
pip install -e 'phuse[dev]'      # aus dem Repo-Root
phuse setup                      # einmalig: lädt das Embedding-Modell (~23 MB) — einzige Netzwerknutzung
```

Ohne Modell läuft alles mit einem nicht-semantischen Hash-Embedder weiter
(`--strict` verhindert die Degradation).

## Nutzung

```bash
phuse index --repo .              # inkrementell (nur geänderte Dateien)
phuse index --repo . --full       # alles neu
phuse q  "wie wird der index serialisiert?" -k 10
phuse q  "ChunkStore" --json -k 5
phuse sym SemanticIndex
phuse status
```

Exit-Codes: `0` Treffer/OK, `1` keine Treffer, `2` Fehler. `--json` liefert
maschinenlesbare Referenzen (`path`, `line_start`, `symbol`, `score`, `via`, `snippet`).

## Architektur in einem Satz

`chunker.py` (tree-sitter-cpp, Symbol-Chunks + Beziehungskanten) → `indexer.py`
(inkrementell per SHA-256) → `store.py` (SQLite: FTS5, Vektoren, Edges) →
`query.py` (BM25 + Cosine, RRF-Fusion, 1-Hop-Expansion) → `cli.py`.

Details und Begründungen: [docs/DESIGN.md](docs/DESIGN.md), Anforderungen:
[docs/SPEC.md](docs/SPEC.md).
