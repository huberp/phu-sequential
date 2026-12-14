# phuse — Specification (Prototype)

Requirements for the local-only semantic code search prototype. Every requirement
carries a stable anchor (`REQ-PHUSE-NN`) as its own heading; sections keep the
`§n` numbering as their stable anchor. Anchors are never renumbered or reused.

## §1 Scope

### REQ-PHUSE-01: Local execution
phuse MUST run fully locally. The `phuse setup` command MUST be the only phuse
command that accesses the network.

### REQ-PHUSE-02: Self-contained artifacts
The prototype MUST keep all artifacts (code, tests, spec, design) under `phuse/`.
The repository top level MUST NOT gain files from the prototype.

### REQ-PHUSE-03: Library-first layering
The library modules (`phuse.store`, `phuse.indexer`, `phuse.query`, `phuse.chunker`,
`phuse.embedder`) MUST provide the full functionality. The CLI MUST be a thin layer
over the library modules.

### REQ-PHUSE-04: No network service
phuse MUST NOT require a network service (no REST endpoint, no mandatory daemon).

## §2 Indexing

### REQ-PHUSE-05: Incremental indexing
`phuse index` MUST index only files whose SHA-256 changed against the index.
Unchanged files MUST NOT trigger embedding recomputation.

### REQ-PHUSE-06: Full re-index
`phuse index --full` MUST rebuild the index for all files.

### REQ-PHUSE-07: Deleted files
`phuse index` MUST remove deleted source files from the index.

### REQ-PHUSE-43: Edge lifecycle
`phuse index` MUST replace the edges of a re-indexed file with the edges of
its new version. Edges of files that are no longer present MUST be removed.
An edge MUST NOT reference a symbol that no chunk in the index carries as its
own symbol after the index run.

### REQ-PHUSE-08: File selection
Indexing MUST cover files with extensions `.cpp .cc .cxx .c .h .hh .hpp .hxx
.ipp .inl`. Indexing MUST additionally cover `.md` files whose repository path
starts with `spec/` or `docs/` (REQ-PHUSE-35). Indexing MUST exclude
`.gitignore` name entries, `build`-like directories, and `.git`, `.github`,
`node_modules`.

### REQ-PHUSE-09: Index location
The index MUST live outside the repository at
`~/.cache/phuse/indexes/<repo-hash>.db`.

## §3 Chunking

### REQ-PHUSE-10: Symbol boundaries
Chunks MUST follow symbol boundaries (functions, methods, class and struct
shells, enums, macros). Chunks MUST NOT follow fixed token windows.

### REQ-PHUSE-11: Doc comments
A comment directly preceding a definition MUST be attached to the definition's
chunk.

### REQ-PHUSE-12: Embedding text
The chunk text used for embeddings MUST contain, in this order: doc comment,
namespace context, symbol, signature, body.

### REQ-PHUSE-13: Large functions
A function above the size limit (2000 characters) MUST be split at statement
boundaries into numbered part chunks (`symbol#i/n`).

### REQ-PHUSE-14: Small declarations
Small declarations (macros, one-line declarations, small enums) MUST be merged
into one preamble chunk per file.

### REQ-PHUSE-15: Parse-error fallback
On parser errors, the file MUST additionally be indexed as line-window chunks.
The file MUST NOT be dropped.

### REQ-PHUSE-35: Markdown scope
phuse MUST index `.md` files under `spec/` and `docs/` of the repository.
`.md` files at any other repository path MUST NOT be indexed.

### REQ-PHUSE-36: Prose chunking
A Markdown document MUST be chunked at `##` and `###` headings. A `#` heading
MUST start the document root chunk. Text before the first heading MUST form
its own chunk. A section shorter than 200 characters MUST be merged into its
parent chunk; a chunk without a parent chunk MUST NOT be merged. Every prose
chunk MUST carry the ancestor heading path as context, with the document
title as its first context entry, and the document title MUST appear exactly
once in the context.

### REQ-PHUSE-37: Anchor aliases
An anchor matching `§<n>(.<n>)*`, `REQ-<a>-<b>`, or `D-<n>` occurring in a
prose chunk MUST be stored as an alias of that chunk. `phuse sym <anchor>`
MUST find the chunk through its aliases. The chunk symbol MUST be the heading
path joined with ` :: `.

### REQ-PHUSE-44: Qualified symbols for out-of-line member definitions
The chunker MUST derive the symbol of a function or method definition from
its fully qualified declarator: the enclosing namespace context followed by
every qualifier of the declarator name. An out-of-line member definition —
constructor, destructor, operator, or method written as `Class::name` — MUST
carry the class qualifier in its symbol (`ns::Class::name`). A definition
inside its class body MUST keep the symbol form it already has. A chunk of
kind `class`, `struct`, or `enum` MUST NOT share its symbol with a chunk of
kind `function`, `method`, or `function-part`. The symbol derivation MUST NOT
change edge extraction, kind assignment, or the lowest-id resolution of
REQ-PHUSE-42: the collision MUST be removed at the symbol, not at the
resolution. Because symbols change, an existing index MUST be rebuilt with
`phuse index --full` (REQ-PHUSE-05).

## §4 Relationships

### REQ-PHUSE-16: Edge extraction
phuse MUST extract relationship edges from the AST: `inherits` (base classes),
`has-a` (field types), `uses` (type occurrences in function bodies), `calls`
(callee identifiers).

### REQ-PHUSE-17: Edge resolution
An edge target MUST be resolved to a known class name when the resolution is
unambiguous. Otherwise the raw source text MUST be kept.

### REQ-PHUSE-18: Graph expansion
`phuse q` MUST expand the top hits by one hop over the edges in both
directions. Expansion hits MUST carry a `via` field and MUST scale their score
by the factor 0.5.

### REQ-PHUSE-19: Expansion opt-out
`--no-expand` MUST disable the graph expansion.

### REQ-PHUSE-38: Heading hierarchy edges
A prose section chunk MUST have a `contains` edge from its nearest emitted
ancestor section chunk. Graph expansion MUST treat `contains` like any other
relation.

## §5 Query

### REQ-PHUSE-20: Hybrid retrieval
`phuse q <query>` MUST combine FTS5 BM25 ranking and vector cosine similarity
via Reciprocal Rank Fusion with k=60.

### REQ-PHUSE-21: Output format
`phuse q` MUST print hits as `path:line: symbol [kind] score`. `--json` MUST
return `path`, `line_start`, `symbol`, `kind`, `score`, `via`, and `snippet`
(maximum 400 characters).

### REQ-PHUSE-22: Symbol lookup
`phuse sym <name>` MUST find chunks by exact or substring symbol match.

### REQ-PHUSE-23: Exit codes
phuse MUST exit with 0 on hits or success, 1 without hits, 2 on errors.

### REQ-PHUSE-24: Machine-readable invocation
`--json` output MUST be machine-readable. phuse MUST NOT prompt and MUST NOT
require a TTY.

### REQ-PHUSE-39: Kind filter
`phuse q` MUST accept `--kind code|spec|all` with default `all`. `code` MUST
restrict the results to chunks with kind other than `section`; `spec` MUST
restrict the results to chunks with kind `section`. Expansion results MUST
obey the same restriction.

### REQ-PHUSE-30: Query correction
phuse MUST compare each query token against the index vocabulary,
case-insensitively. A token with length at least 4 that is not in the
vocabulary MUST be corrected to a vocabulary word. Tokens with length below 4
MUST NOT be corrected.

### REQ-PHUSE-31: Correction candidates
A correction candidate MUST share at least 2 character trigrams with the query
token. The Damerau-Levenshtein distance of a candidate MUST NOT exceed the
limit for the token length: 1 for lengths 4 to 5, 2 for lengths 6 to 9, and 3
for lengths 10 and above. phuse MUST select the candidate with the smallest
distance. Ties are broken by the shortest word, then by lexicographic order.

### REQ-PHUSE-32: Corrected search
When at least one token is corrected, phuse MUST rank only the corrected
query. The original query MUST NOT contribute results. Every result MUST carry
the applied corrections in a `corrections` field. The human-readable output
MUST print one note line per correction before the hits.

### REQ-PHUSE-33: Vocabulary
The vocabulary MUST contain the lowercased identifier tokens of chunk symbols
and chunk text, including snake_case and camelCase parts. Rebuilding the
vocabulary MUST NOT recompute embeddings.

### REQ-PHUSE-34: Correction opt-out
`--no-correct` MUST disable the query correction for one `phuse q` call.
Corrections MUST NOT be applied and MUST NOT appear in the output.

## §6 Embeddings


### REQ-PHUSE-25: Default model
The default embedding model MUST be `all-MiniLM-L6-v2` (quantized ONNX,
384 dimensions), loaded from `~/.cache/phuse/models/`.

### REQ-PHUSE-26: Model setup
`phuse setup` MUST download the tokenizer and the model into
`~/.cache/phuse/models/`. `phuse setup` MUST skip existing files.

### REQ-PHUSE-27: Degraded mode
Without the model, phuse MUST fall back to a deterministic hash embedder and
MUST print a warning to stderr. `--strict` MUST abort with exit code 2 instead.

## §7 Robustness

### REQ-PHUSE-28: Store concurrency
The SQLite database MUST run in WAL mode. Per-file replacement in the index
MUST be transactional.

### REQ-PHUSE-29: No silent corruption
A parse, embedding, or database error MUST abort the operation with exit code 2,
or MUST route the affected file through the fallback path (REQ-PHUSE-15). An
error MUST NOT produce silently wrong results.

## §8 Graph export

### REQ-PHUSE-40: GraphML export
`phuse graph` MUST export chunks as nodes and the stored edges as edges of one
directed GraphML document. `--out` MUST set the output path; the default MUST
be `phuse.graphml` in the current working directory. Node identifiers MUST be
the chunk ids.

### REQ-PHUSE-41: Graph attributes
Every exported node MUST carry the attributes `label` (the chunk symbol),
`kind`, `path`, and `line_start`. Every exported edge MUST carry the attribute
`rel`. The document MUST declare each attribute with a GraphML `key`.

### REQ-PHUSE-42: Export filters and endpoint resolution
`--kind code|spec|all` with default `all` MUST restrict the exported nodes
with the semantics of REQ-PHUSE-39. `--rel` MUST accept a comma-separated
list of relation names and MUST restrict the exported edges to them. An edge
endpoint symbol MUST resolve to the chunk with the lowest id carrying that
symbol. An edge MUST be dropped when an endpoint is a chunk that the kind
filter excludes. An edge with relation `calls` whose endpoint is not a chunk
symbol MUST be dropped. An edge endpoint that is not a chunk symbol and has a
relation other than `calls` MUST be exported as an external node with `kind`
`external` when no kind filter is set. When a kind filter is active, such an
edge MUST be dropped instead: external nodes exist only in unfiltered exports.
External nodes carry `label` set to the endpoint symbol; for external nodes,
`path` MUST be empty and `line_start` MUST be 0. An external node MUST be
exported only when a kept edge references it.
