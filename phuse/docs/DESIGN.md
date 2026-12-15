# phuse — Design (Prototype)

Implementation of the requirements from [SPEC.md](SPEC.md). Every decision
carries a stable anchor (`D-PHUSE-NN`) as its own heading and names the
requirements it serves. Anchors are never renumbered or reused.

## Decision index

| Anchor | Decision (one line) | Requirements |
| --- | --- | --- |
| D-PHUSE-01 | Library layer without a service; the CLI is a thin consumer | REQ-PHUSE-03, REQ-PHUSE-04 |
| D-PHUSE-02 | Symbol-boundary chunking from the tree-sitter AST | REQ-PHUSE-10 |
| D-PHUSE-03 | Embedding text order: doc comment, context, symbol, signature, body | REQ-PHUSE-12 |
| D-PHUSE-04 | Doc comments attach to the following chunk | REQ-PHUSE-11 |
| D-PHUSE-05 | Split large functions, merge small declarations | REQ-PHUSE-13, REQ-PHUSE-14 |
| D-PHUSE-06 | Line-window fallback on parser errors | REQ-PHUSE-15 |
| D-PHUSE-07 | Quantized ONNX MiniLM via `onnxruntime` + `tokenizers` | REQ-PHUSE-25 |
| D-PHUSE-08 | Deterministic hash embedder as degraded mode | REQ-PHUSE-27 |
| D-PHUSE-09 | One SQLite file per repo with FTS5 | REQ-PHUSE-09 |
| D-PHUSE-10 | Vectors as float32 BLOBs with NumPy brute force | REQ-PHUSE-20 |
| D-PHUSE-11 | WAL mode and transactional per-file replacement | REQ-PHUSE-28, REQ-PHUSE-29 |
| D-PHUSE-12 | Hybrid retrieval via Reciprocal Rank Fusion | REQ-PHUSE-20 |
| D-PHUSE-13 | Graph expansion instead of relationship chunks | REQ-PHUSE-16 to REQ-PHUSE-19 |
| D-PHUSE-14 | CLI contract: exit codes 0/1/2, `--json`, no prompts | REQ-PHUSE-21 to REQ-PHUSE-24 |
| D-PHUSE-15 | Accepted gap: `#ifdef` branches indexed twice | REQ-PHUSE-10 |
| D-PHUSE-16 | Typo-tolerant query correction via trigram overlap + edit distance against an index vocabulary | REQ-PHUSE-30 to REQ-PHUSE-34 |
| D-PHUSE-17 | Heading-based prose chunker for `spec/` + `docs/` Markdown | REQ-PHUSE-35, REQ-PHUSE-36 |
| D-PHUSE-18 | Spec anchors (`§n`, `REQ-a-b`, `D-nn`) as chunk aliases findable via `phuse sym` | REQ-PHUSE-37 |
| D-PHUSE-19 | One unified ranking with a post-fusion `--kind` filter | REQ-PHUSE-39 |
| D-PHUSE-20 | Heading hierarchy as `contains` edges; code↔spec cross-link deferred | REQ-PHUSE-38 |
| D-PHUSE-21 | GraphML export via stdlib `xml.etree`; ids are chunk ids; unresolved endpoints become external nodes in unfiltered exports, cause edge drops under a kind filter | REQ-PHUSE-40 to REQ-PHUSE-42 |
| D-PHUSE-22 | Edges carry their source file; per-file replacement on re-index | REQ-PHUSE-43 |
| D-PHUSE-23 | Symbols from the full declarator path: qualified identifiers keep every `Class::` segment | REQ-PHUSE-44 |

## D-PHUSE-01: Library layer without a service

`index_repo(store, embedder, repo)` and `search(store, embedder, query)` are
the two primary API entry points. The CLI consumes only this layer. A future
MCP server or hook adapter consumes the same library (REQ-PHUSE-03,
REQ-PHUSE-04).

## D-PHUSE-02: Symbol-boundary chunking

`function_definition`, `class_specifier`, `struct_specifier`,
`enum_specifier`, and macros define chunk boundaries. Classes are indexed as a
shell chunk (header + fields) plus one chunk per method. Methods are the
semantic search unit; the class shell carries fields and inheritance.
Namespaces become part of symbol and embedding text
(`phu::SemanticIndex::insert`), so embeddings can distinguish class paths.
Template headers are prepended to the signature (REQ-PHUSE-10).

## D-PHUSE-03: Embedding text order

The embedding text reads: doc comment → namespace context → symbol → signature
→ body. Embedding models weight early tokens stronger; the comment and the
symbol path anchor the chunk semantically, while the body alone often does not
(REQ-PHUSE-12).

## D-PHUSE-04: Doc comments attach to the following chunk

Comments are collected as preceding sibling nodes and attached to the next
chunk. Doxygen text often carries the semantics that the body does not express
(REQ-PHUSE-11).

## D-PHUSE-05: Split large functions, merge small declarations

Large functions are split at `compound_statement` child boundaries (~1200
characters per part); a cut never lands inside an expression. Small
declarations (macros, one-liners) go into the per-file preamble chunk, so
mini-chunks do not clog the index (REQ-PHUSE-13, REQ-PHUSE-14).

## D-PHUSE-06: Line-window fallback on parser errors

`tree.root_node.has_error` adds line-window chunks (80 lines). Macro-heavy or
intentionally non-compiling files stay searchable; the symbol chunks from the
parsed parts are preserved. The file is never dropped (REQ-PHUSE-15).

## D-PHUSE-07: Quantized ONNX MiniLM

The model is `Xenova/all-MiniLM-L6-v2` (quantized ONNX, 384 dim) via
`onnxruntime` + `tokenizers`, deliberately without
`sentence-transformers`/`transformers` to keep the dependency load small. Mean
pooling over the attention mask, L2 normalization; cosine similarity is
therefore a dot product (REQ-PHUSE-25).

## D-PHUSE-08: Deterministic hash embedder as degraded mode

Without the model, a deterministic hash embedder takes over (feature hashing,
384 dim). It is not semantic: vector ranking carries no semantic signal, but
FTS5 remains fully functional, and tests run deterministically without a model
download. `--strict` aborts instead (REQ-PHUSE-27).

## D-PHUSE-09: One SQLite file per repo with FTS5

The store is one SQLite file at `~/.cache/phuse/indexes/<sha1(repo-path)[:16]>.db`
with the tables `files`, `chunks`, `embeddings`, `edges`, `chunks_fts` (FTS5,
rowid = chunk.id). BM25 is the strongest single signal on code (exact
identifiers), and FTS5 works without extensions or extra processes
(REQ-PHUSE-09).

## D-PHUSE-10: Vectors as float32 BLOBs with NumPy brute force

Brute-force cosine over in-memory vectors is sufficient below 50k chunks
(< 10 ms) and avoids a native extension dependency in the prototype. The
production path is `sqlite-vec` (drop-in for the `embeddings` table) or HNSW
beyond ~100k chunks (REQ-PHUSE-20).

## D-PHUSE-11: WAL mode and transactional per-file replacement

Parallel readers (CLI + API) do not block each other; each file is replaced
atomically. A crash leaves the previous file state (REQ-PHUSE-28,
REQ-PHUSE-29).

## D-PHUSE-12: Hybrid retrieval via Reciprocal Rank Fusion

The FTS5 ranking (BM25) and the vector ranking (cosine) are combined via RRF
with k=60. RRF is robust against the scale difference of the two signals and
needs no tuning (REQ-PHUSE-20).

## D-PHUSE-13: Graph expansion instead of relationship chunks

Edges are produced in the same parse run as the chunks (cheap):
`base_class_clause` → `inherits`, field types → `has-a`, `type_identifier` in
the function body → `uses`, `call_expression` → `calls`. Targets are resolved
against the set of known class names (unambiguous → canonical symbol;
otherwise raw text). At query time: one hop in both directions, neighbors with
score × 0.5, marked via `via` — the user sees why a hit is listed.
Relationships are deliberately not indexed as their own embedding chunks:
they bloat the index and displace real code hits; the precise relationship
semantics come from the graph (REQ-PHUSE-16 to REQ-PHUSE-19).

## D-PHUSE-14: CLI contract

Exit codes 0/1/2, `--json` with stable fields, no prompts. This is the future
hook/MCP contract: a wrapper passes through the same machine output without
changing the CLI. `phuse setup` is the only network path and skips existing
files (REQ-PHUSE-21 to REQ-PHUSE-24).

## D-PHUSE-15: Accepted gap — `#ifdef` branches indexed twice

Preprocessor branches produce chunks for both branches; deduplication only
applies to identical edges, not chunks. Accepted for the prototype; the
production path resolves this via `cond` metadata (REQ-PHUSE-10).

## D-PHUSE-16: Typo-tolerant query correction

The vocabulary is a SQLite table rebuilt from chunk symbols and chunk text at
the end of every index run: identifier tokens are lowercased, snake_case and
camelCase parts are split (`rendezvous_` also yields `rendezvous`). Rebuilding
re-reads stored chunks only — no embedding recomputation (REQ-PHUSE-33).

Correction runs in the query path, in memory: a token with length at least 4
that is not in the vocabulary is corrected to the vocabulary word with the
smallest Damerau-Levenshtein distance, gated by at least 2 shared character
trigrams, with the length-adaptive distance limit 1/2/3 (REQ-PHUSE-30,
REQ-PHUSE-31). When a correction exists, the corrected query replaces the
original for ranking: the original's FTS prefixes (`is*`, `what*`) and its
vector ranking are noise-dominated by the misspelled token, and merging both
lists lets chunks that match common prefixes outvote the corrected hits —
measured on this repository, `what is rendevouzes doing` returned HostTrace
noise at rank 1 under weighted merging and LaneEngine hits under replacement.
Every result carries the `corrections` field, and the human output prints one
note line per correction (REQ-PHUSE-32).

Rejected alternatives: Soundex/Metaphone model the pronunciation of natural
names and collide heavily on short compound identifiers; `spellfix1` requires
a compile-time SQLite flag that stock CPython builds do not enable; an FTS5
trigram table would duplicate the correction in SQL while the vocabulary path
reuses the existing hybrid machinery and stays extension-free. The
length-adaptive limits are required in practice: `rendevouzes` → `rendezvous`
has distance 3 (length 11, limit 3), while the same limit at length 8 produced
a measured false positive, `concepts` → `accepts` (distance 3): a valid
natural word absent from the code vocabulary was corrected to an unrelated
identifier. Limits 1 (length 4–5), 2 (6–9), 3 (≥ 10) block that case and keep
the motivating one. Residual limitation: a valid natural word with a
distance-compliant vocabulary neighbor can still be corrected; `--no-correct`
is the escape hatch (REQ-PHUSE-34). With Markdown indexing (D-PHUSE-17), the
vocabulary gains prose words: common English words that occur in `spec/` or
`docs/` become known tokens and are no longer correction candidates.

## D-PHUSE-17: Heading-based prose chunker

`spec/` and `docs/` Markdown is chunked at `##` and `###` headings; `#` starts
the document root chunk; text before the first heading forms its own chunk;
deeper levels stay in the body. Sections below 200 characters merge into their
parent chunk — the prose analog of the code preamble chunk; children of a
merged section re-attach to the nearest emitted ancestor, so `contains` edges
always point at real chunks. The chunk symbol is the heading path joined with
` :: `; the context carries the document title first; the embedding text
follows the same context-first order as code (D-PHUSE-03). No tree-sitter, no
fallback path — Markdown cannot fail to parse (REQ-PHUSE-35, REQ-PHUSE-36).

## D-PHUSE-18: Anchors as aliases

Anchors (`§<n>(.<n>)*`, `REQ-<a>-<b>`, `D-<n>`) found in a chunk's text are
stored in a `chunk_aliases` table. `chunks_for_symbol` falls back to the alias
table when the exact symbol lookup misses, so `phuse sym REQ-24-17`,
`phuse sym §22.3`, and `phuse sym D-69` land on the chunk that cites or owns
the anchor — including the decision-index table, whose single chunk carries
all `D-nn` anchors it lists (REQ-PHUSE-37).

## D-PHUSE-19: Unified ranking with kind filter

Code and prose chunks compete in one RRF ranking; `--kind code|spec|all`
(default `all`) filters the fused list before the top-k cut and applies to
expansion results as well. Filtering after fusion keeps one contract and one
score scale; the `kind` field makes provenance visible. A separate index or
per-kind weighting would duplicate machinery without answering any query that
the filter cannot (REQ-PHUSE-39).

## D-PHUSE-20: Heading hierarchy as `contains` edges

Every emitted prose section gets a `contains` edge from its nearest emitted
ancestor section, stored in the existing `edges` table. Graph expansion
treats `contains` like `inherits` or `calls`: a hit on `§22` pulls its
subsections in at score × 0.5 with `via` provenance. The code↔spec cross-link
(code comments citing `§n` → `specified-by` edges) is deliberately deferred to
its own step; this decision only covers structure internal to the documents
(REQ-PHUSE-38).

## D-PHUSE-21: GraphML export

`phuse graph` writes one directed GraphML document with stdlib `xml.etree` —
no new dependency, and GraphML is the tool-independent exchange standard that
Gephi, yEd, Cytoscape, NetworkX, and igraph all read (GEXF would be the
Gephi-private choice; DOT binds the output to a layout engine, both wrong for
a tool-agnostic export). Node ids are the chunk ids, which are already
deterministic given identical index content; each edge endpoint symbol
resolves to the lowest-id chunk carrying that symbol. Unresolved endpoints —
types the repository only consumes, such as JUCE `Component` or `String` —
are exported as external nodes (`kind` `external`) instead of being dropped:
the type docking points of the codebase stay visible in the graph. External
nodes are created only for the type-carrying relations (`inherits`, `uses`,
`has-a`) and never for `calls`: unresolved call targets are almost entirely
method names on external containers (`push_back`, `begin`), which would flood
the graph with noise, while the interesting external signal is which types
the code docks onto. Externals are created in a second pass over kept edges
only, so a `--kind spec` export naturally contains none (their code neighbors
are filtered out first) — the first implementation created them eagerly and
leaked externals into filtered exports, which the tests caught. The visual
mapping (color by kind, edge color by relation, size by in-degree)
stays a Gephi-side decision instead of being baked into the export
(REQ-PHUSE-40 to REQ-PHUSE-42).

## D-PHUSE-22: Edges carry their source file

The `edges` table stores the file each edge was extracted from, and
`replace_file` deletes that file's old edges before inserting the new ones.
Without this, renamed or refactored symbols left stale edges behind: symbols
that no chunk carried anymore, which surfaced as external-external node pairs
in the GraphML export and as dead expansion targets in queries — silently
wrong data, found by the `--kind spec` export containing external nodes that
must not exist (REQ-PHUSE-43). Legacy databases without the `path` column are
migrated by dropping the `edges` table; one `phuse index --full` run rebuilds
it.

## D-PHUSE-23: Symbols from the full declarator path

`_func_name` (chunker.py:64) walks the declarator breadth-first and returns
the first identifier-like node, so the out-of-line definition
`LaneCommand::LaneCommand(...)` in a namespace yields the class's symbol and
collides with it (REQ-PHUSE-44). The tree-sitter-cpp AST puts the full
qualifier chain inside the `function_declarator`'s declarator field as a
`qualified_identifier` whose name children, in source order, are
`namespace_identifier` segments (the class qualifiers) followed by the member
name — an `identifier`, `destructor_name` (keeping the `~`), `operator_name`
(keeping e.g. `operator==`), or `template_function`. A return-type qualifier
such as `LaneCommand::UPtr` sits outside the `function_declarator` and is
never part of that chain, so it cannot leak into the symbol.

The design replaces the single-name result with a name path: a new helper
follows the declarator field through pointer and reference wrappers until it
reaches a `qualified_identifier` and returns all of its name parts;
`_handle_function` joins this path after the namespace context that `_walk`
accumulates, so
`ns::Class::Ctor`, `ns::Class::~Ctor`, `ns::Class::method` and
`ns::Class::operator==` become the symbols, and nested qualifiers
(`Outer::Inner::method`) are kept segment by segment. When the chain contains
no `qualified_identifier` — free functions and in-class definitions — the
helper falls back to today's innermost-name behavior, which is what keeps
REQ-PHUSE-44's in-class symbol form unchanged. Kind assignment stays
untouched: out-of-line members keep `kind=function` because the class
qualifier lives in the declarator, not in the context list.

Consequences stay inside the chunker: function-part symbols inherit the
qualified base (`ns::Class::Ctor#i/n`, REQ-PHUSE-13) while the parked
edge-vs-part mismatch (FOR_LATER) is unchanged; the embedding text picks the
qualified symbol up via REQ-PHUSE-12; the vocabulary gains the qualifier
parts through the existing camelCase splitting. No store schema change, so
no table migration — but existing symbols shift, hence one
`phuse index --full` rebuild (REQ-PHUSE-05), after which the 54 previously
edgeless class chunks carry their `inherits`/`has-a` edges again. Mirrored
by tests on an out-of-line fixture: constructor, destructor, operator, and
plain method symbols, the collision prohibition of REQ-PHUSE-44, and the
unchanged in-class form; the FOR_LATER entry "out-of-line constructor
symbol collides with class symbol" leaves the list through this step.
