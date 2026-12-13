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
