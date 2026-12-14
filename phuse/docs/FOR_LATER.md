# For Later

Sole purpose of this document: parking ideas that are deliberately deferred.
Nothing here is committed to a release, and entries impose no requirement.
An entry moves out by becoming spec requirements (REQ-PHUSE-nn) in its own
spec → design → implementation step; it is then removed from this list.

## Parked

### Code↔Spec cross-link (parked 2025-12-13, decided in the spec/docs indexing interview)

Code comments cite spec sections (`§n`, `sec. 20`, `REQ-nn`); the prose index
(D-PHUSE-17) already carries those anchors as chunk aliases. Parked idea:
extract the citations from code chunks and store `specified-by` edges from the
code chunk to the spec chunk, so queries like "which code implements §22.3"
resolve over the graph. Expansion machinery, the `edges` table, and the alias
lookup already exist; the new work is citation extraction (regex over code
chunks) plus anchor normalization between the `§n` and `sec. n` spellings.

Deferred because the first markdown step was already scope-worthy on its own;
the cross-link adds ~30 % to spec/impl/tests for a feature that only pays off
once prose chunks exist and have proven useful in practice. Prerequisite
(shipped): markdown indexing, REQ-PHUSE-35..39.

## Parked: edge symbols for function-part chunks

Large functions are chunked as `function-part` chunks with symbols like
`phu::arpeggiator::registerDefaultCommands#1/5`, but the edges extracted from
their bodies carry the base symbol (`...registerDefaultCommands`), which no
chunk carries as its own symbol. Every part-split function therefore
permanently resolves as external in the graph export (observed: 182 externals
on this repo even with correct per-file edge replacement). A clean fix
attributes edges per part or makes symbol resolution part-aware, and also
affects query neighbor expansion — its own Spec -> Design -> Impl step.

## Parked: Porter stemming for the BM25 branch

Analysis (2026): stop words were rejected outright — BM25 IDF already
downweights frequent words, and MiniLM needs natural text in `embed_text`.
Stemming has a real but small benefit: FTS5 prefix matching
(`'"term"*'` in `Store.search_fts`) covers query-shorter-than-index
(`serial*` -> `serialization`); Porter would only add the remaining
directions (`processing` -> `process`, `lanes` -> `lane`). In prose both
inflections usually co-occur in the same chunk, and the cosine branch of
the RRF fusion already absorbs morphological gaps, so the expected effect
is 0-3 ranking changes and near-zero recall flips on this corpus.

The fix itself is cheap: `tokenize='porter unicode61'` on `chunks_fts`
plus a DROP/recreate migration (another `phuse index --full`), keeping
`embed_text` and the typo-correction vocabulary unstemmed. What keeps it
parked: there is no eval set to prove the benefit, and `bm25()` scores
shift everywhere, so the documented verification examples would need
rechecking. The higher-value prerequisite is a small eval harness
(20-40 query -> expected-hit pairs, Recall@10 over both branches), which
would also pay off for future changes to k, RRF weights, embedder, or
typo-correction parameters. Revisit stemming only on top of that harness.
Porter is English-only; German prose would actively regress under it.
