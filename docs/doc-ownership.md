# Documentation Ownership (single source of truth)

Every fact has exactly one owner. Other documents reference the owner by anchor instead of restating the fact. A restated fact drifts: it needs an edit in every copy, costs context tokens on every injection, and the copies silently disagree.

| Fact | Owner | Other documents |
| --- | --- | --- |
| Behaviour, rules, ranges, defaults, value lists | `spec/` (anchors `S-SEQ-<NN>`, `REQ-SEQ-<NN>`) | Reference the anchor. Do not copy the rule text. |
| Module structure, interfaces, algorithms, data flow | `docs/architecture/` | Reference the module (`M14`, `S-SEQ-403`). |
| Why a choice was made, rejected alternatives, consequences | `docs/architecture/10-design-decisions.md` (`D-SEQ-<NN>`) | Cite `D-SEQ-<NN>`. Do not repeat the rationale. |
| Which test covers which requirement | `docs/test-matrix.md` | One row: ID, anchors, test intent. No requirement text. |
| File, test and decision lookup per module | `docs/module-map.md` | Rows hold names and links only. |
| Declarations (struct fields, enumerators, parameter lists) | The header or table in code | Describe the intent, not the list. For lane parameters: `src/LaneParameterTable.h`. |
| End-user behaviour | `docs/USER_GUIDE.md` | May paraphrase the spec for readers. Exempt from the duplicate check. |

## Rules

1. Normative keywords (`MUST`, `SHALL`, `SHOULD` in capitals) appear only in `spec/`. Architecture, decisions and the test matrix state design and intent in plain words and cite the requirement.
2. A decision record states the decision, the reason and the consequence. It cites the spec section for the rule and does not list modes, values or defaults.
3. A test-matrix row names the requirement anchor and the test intent. It does not restate the requirement.
4. A code snippet in an architecture document shows an interface that readers need to implement against. It does not list data that the code already lists in one place (parameter tables, enumerator lists, field lists). Point to the file.
5. A new lane parameter is added in one place per layer: the spec table (S-SEQ-12, S-SEQ-20), `LaneParameters` and `RawLaneParameterValues`, and one row of `parameter_table::table()`. The layout, reader, state and apply code are loops over that table. Do not add a parallel per-parameter list.
6. When the same sentence is needed in two places, keep it in the owner and replace the other with a reference.

## Enforcement

`cmake -P scripts/check_doc_single_source.cmake` fails when

- a sentence or table cell of 80 or more characters appears in two different files under `spec/` or `docs/`, or
- a normative keyword appears under `docs/` (outside the exempt files).

The script runs in CI next to the Catch2 guard and as a post-tool hook (`.github/hooks/doc-single-source-guard.json`). Legitimate repeats go into `scripts/doc-single-source-allowlist.txt` (one substring per line, keep it short). The check detects copy-paste only; paraphrased duplicates remain a review item (rules 2 to 4).
