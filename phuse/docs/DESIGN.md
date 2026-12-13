# phuse — Design (Prototype)

Implementation of the requirements from [SPEC.md](SPEC.md). Each section states
the decision and its rationale; deviations from production-grade paths are
marked as such.

## 1. Overall architecture

```
phuse/
├── pyproject.toml          own package, own entry point `phuse`
├── src/phuse/
│   ├── chunker.py          tree-sitter-cpp → symbol chunks + relationship edges
│   ├── embedder.py         ONNX MiniLM / hash fallback
│   ├── indexer.py          incremental repository indexing (SHA-256)
│   ├── store.py            SQLite: chunks, FTS5, embeddings, edges
│   ├── query.py            hybrid retrieval (BM25 + cosine, RRF), graph expansion
│   └── cli.py              subcommands index/q/sym/status/setup
├── tests/
└── docs/                   SPEC + DESIGN (this document)
```

Library layer without a service: `index_repo(store, embedder, repo)` and
`search(store, embedder, query)` are the two primary API entry points; the CLI
consumes only this layer (REQ-PHUSE-03, REQ-PHUSE-04). A future MCP server or
hook adapter would consume the same library.

## 2. Chunking decisions (REQ-PHUSE-10 to REQ-PHUSE-15)

- **Symbol boundaries, not windows**: `function_definition`,
  `class_specifier`, `struct_specifier`, `enum_specifier`, macros. Classes are
  indexed as a shell chunk (header + fields) plus one chunk per method —
  methods are the semantic search unit; the class shell carries fields and
  inheritance.
- **Context stack**: namespaces become part of symbol and embedding text
  (`phu::SemanticIndex::insert`), so embeddings can distinguish class paths.
- **Doc comments** are collected as preceding sibling nodes and attached to the
  following chunk — Doxygen text often carries the semantics that the body does
  not express.
- **Template headers** are prepended to the signature, so generic functions are
  findable via their parameters.
- **Large functions** are split at `compound_statement` child boundaries
  (~1200 characters per part); a cut never lands inside an expression.
- **Small declarations** (macros, one-liners) go into the per-file preamble
  chunk, so mini-chunks do not clog the index.
- **Fallback**: `tree.root_node.has_error` adds line-window chunks (80 lines) —
  macro-heavy or intentionally non-compiling files stay searchable; the symbol
  chunks from the parsed parts are preserved.
- Known gap: preprocessor branches (`#ifdef`) produce chunks for both branches;
  deduplication only applies to identical edges, not chunks. Accepted for a
  prototype; the production path resolves this via `cond` metadata.

## 3. Embeddings (REQ-PHUSE-25 to REQ-PHUSE-27)

`Xenova/all-MiniLM-L6-v2` (quantized ONNX, 384 dim) via `onnxruntime` +
`tokenizers` — deliberately without `sentence-transformers`/`transformers` to
keep the dependency load small. Mean pooling over the attention mask,
L2 normalization; cosine similarity is therefore a dot product.

Embedding text (order weights early tokens stronger):
doc comment → namespace context → symbol → signature → body.

**Degradation**: without the model, a deterministic hash embedder takes over
(feature hashing, 384 dim). It is *not semantic* — vector ranking then carries
no semantic signal, but FTS5 remains fully functional, and tests run
deterministically without a model download (REQ-PHUSE-27).

## 4. Storage (REQ-PHUSE-09, REQ-PHUSE-28, REQ-PHUSE-29)

One SQLite file per repo (`~/.cache/phuse/indexes/<sha1(repo-path)[:16]>.db`),
tables: `files` (SHA-256 per path), `chunks`, `embeddings` (float32 BLOB),
`edges`, `chunks_fts` (FTS5, rowid = chunk.id).

- **FTS5 instead of an external vector DB**: BM25 is the strongest single
  signal on code (exact identifiers), and FTS5 works without extensions or
  extra processes.
- **Vectors as BLOB + NumPy brute force** instead of sqlite-vec/HNSW: at the
  target size (< 50k chunks) brute force is sufficient (< 10 ms), and the
  prototype carries no native extension dependency. Production path:
  `sqlite-vec` (drop-in for the `embeddings` table) or HNSW beyond ~100k
  chunks.
- **WAL + transactional `replace_file`**: parallel readers (CLI + API) do not
  block each other; each file is replaced atomically, a crash leaves the
  previous file state (REQ-PHUSE-28, REQ-PHUSE-29).

## 5. Retrieval (REQ-PHUSE-16 to REQ-PHUSE-21)

- **Hybrid**: the FTS5 ranking (BM25) and the vector ranking (cosine) are
  combined via Reciprocal Rank Fusion (k=60). RRF is robust against the scale
  difference of the two signals and needs no tuning.
- **Graph expansion** (REQ-PHUSE-16 to REQ-PHUSE-19): edges are produced in the
  same parse run as the chunks (cheap): `base_class_clause` → `inherits`,
  field types → `has-a`, `type_identifier` in the function body → `uses`,
  `call_expression` → `calls`. Resolution against the set of known class names
  (unambiguous → canonical symbol; otherwise raw text). At query time: one hop
  in both directions, neighbors with score × 0.5, marked via `via` — the user
  sees why a hit is listed. Relationships are deliberately **not** indexed as
  their own embedding chunks: they bloat the index and displace real code hits;
  the precise relationship semantics come from the graph.
- **Symbol level** (`phuse sym`): exact/LIKE symbol search over the `symbol`
  index.

## 6. CLI contract (REQ-PHUSE-20 to REQ-PHUSE-24)

Exit codes 0/1/2, `--json` with stable fields, no prompts. This is the future
hook/MCP contract: a wrapper can pass through the same machine output without
changing the CLI. `phuse setup` is the only network path (REQ-PHUSE-01,
REQ-PHUSE-26) and skips existing files.

## 7. Known limitations of the prototype

- C++ name resolution is heuristic (tree-sitter without semantics);
  macro-generated definitions appear as call/text, not as a symbol chunk.
- `#ifdef` branches are indexed twice (see §2).
- No token-budget limit beyond `k` (only the snippet cut at 400 characters).
- No parallel parsing; irrelevant at the size of the phu-sequential repository.
