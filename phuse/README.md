# phuse — local-only semantic code search (Prototype)

Semantic search over a C++ codebase, fully local: tree-sitter chunking,
optional ONNX embeddings, SQLite + FTS5 hybrid retrieval with graph expansion
over class relationships. A CLI for indexing and queries, plus a library layer
(`phuse.store`, `phuse.indexer`, `phuse.query`) with no network service.

This directory is self-contained: code, tests, spec, and design live only here
(`docs/SPEC.md`, `docs/DESIGN.md`). Nothing is added at repository top level,
and the plugin spec/architecture docs (`spec/`, `docs/`) are not touched.

## Installation

```bash
pip install -e 'phuse[dev]'      # from the repository root
phuse setup                      # one-time: downloads the embedding model (~23 MB) — the only network use
```

Without the model, everything keeps working with a non-semantic hash embedder
(`--strict` prevents the degradation).

## Usage

```bash
phuse index --repo .              # incremental (only changed files)
phuse index --repo . --full       # rebuild everything
phuse q  "how are lane parameters serialized?" -k 10
phuse q  "what does the spec say about lane restart" --kind spec   # only spec/docs chunks
phuse q  "what is rendevouzes doing" -k 5        # typo-tolerant: prints `note: corrected 'rendevouzes' -> 'rendezvous'`
phuse q  "..." --no-correct                      # disable query correction
phuse q  "InputRendezvous" --json -k 5           # real symbol of this repo
phuse sym §22.3                                  # spec anchors via aliases: REQ-nn, §n, D-nn
phuse graph --out phuse.graphml                  # full graph as GraphML (Gephi, yEd, Cytoscape, NetworkX)
phuse graph --kind code --rel inherits,calls     # filtered subgraph
phuse status
```

Exit codes: `0` hits/ok, `1` no hits, `2` error. `--json` returns
machine-readable references (`path`, `line_start`, `symbol`, `score`, `via`,
`snippet`).

## Architecture in one sentence

`chunker.py` (tree-sitter-cpp, symbol chunks + relationship edges) →
`prose.py` (heading-based Markdown chunking for `spec/` + `docs/`, anchor
aliases, `contains` hierarchy edges) → `indexer.py` (incremental via SHA-256)
→ `store.py` (SQLite: FTS5, vectors, edges, aliases, vocabulary) → `query.py`
(BM25 + cosine, RRF fusion, typo-tolerant query correction, `--kind` filter,
1-hop expansion) → `cli.py`. `graph.py` exports the stored graph as GraphML
for external tools such as Gephi.

Details and rationale: [docs/DESIGN.md](docs/DESIGN.md), requirements:
[docs/SPEC.md](docs/SPEC.md).
