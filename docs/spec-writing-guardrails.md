# Spec Writing Guardrails

**Status:** active. Applies to **new and edited** spec text under `spec/`. Existing text is not rewritten retroactively; adopt the rules when a section is touched.

## Scope and adoption in phu-sequential

The `spec/` set stays the source of truth ([spec/README.md](../spec/README.md)). These guardrails govern *writing style* only.

| Rule group | Adoption |
| --- | --- |
| G1.2–G1.6, G3.4–G3.14, G4, G6 | **Adopted** for new and edited text. |
| G1.1 | **Adopted with a change**: only self-invented abbreviations and acronyms are banned (see G1.1). |
| G2.1, G2.1a | **Not required.** Spec files keep the existing numbered-section layout (`## n. Title`, `### n.m`). |
| G2.3 | **Adopted** as a guideline (about 200 lines per file; split longer concerns). |
| G3.1, G3.2 | **Relaxed**: prefer one fact per sentence and 25 words or fewer in new text; no retroactive rewrite. |
| G5.1, G5.2 | Mapped to `spec/README.md` (index with status and dependencies) and the glossary, if one exists. |
| G6.3 anchor format | **Adopted**: all anchors use `<KIND>-SEQ-<NN>`. Never renumber or reuse an anchor. |

Everything below is the rule text. Where a rule conflicts with the table above, the table wins.

## Purpose

A guardrail is a rule that constrains how a spec states facts. A spec defines one concern. The goal is a spec set that supports indexing, cross-referencing, dependency extraction, and token efficiency.

## Vocabulary

Every spec uses only these relation verbs.

- `is` : defines an entity.
- `is responsible for` : states the duty of an entity.
- `consists of` : states composition. The right side names entities only.
- `depends on` : states a dependency on a named entity.
- `calls` : states that an entity invokes another entity.
- `notifies` : states that an entity sends events to another entity.
- `relates to` : states any other relation.

A spec describes functionality. A spec MUST NOT describe implementation details. A design is derived from a spec; implementation concerns belong in the architecture ([README.md](README.md)).

This document uses RFC 2119 keywords. MUST, MUST NOT, SHOULD, and MAY are normative. A spec uses these keywords for requirements only.

## Module G1: Identity

G1.1: A named thing MUST have a speaking name. A speaking name uses CamelCase. A name MUST NOT use a self-invented abbreviation or acronym. Widely known industry terms and acronyms MAY be used as they are, for example `MIDI`, `VST3`, `BPM`, `PPQ`, `DAW`, `UI`, `CPU`. Project identifiers (`S-SEQ-NN`, `REQ-SEQ-NN`, `D-SEQ-NN`, `A-nn`, `Mnn`) are allowed.
G1.2: A named thing MUST be defined exactly once. The definition is the single source of truth.
G1.3: A spec MUST NOT use a synonym for a named thing. A spec MUST NOT use a pronoun that refers to a named thing across a sentence boundary.
G1.4: A named thing MUST be defined before or at first use. A use of an undefined name is a spec error.
G1.5: A glossary SHOULD list every named thing with a link to its definition.
G1.6: A name MUST be singular. A name MUST NOT collide with another name.

## Module G2: Structure

G2.1: A spec covers one concern. (The section template `purpose`, `definitions`, `requirements`, `interfaces`, `dependencies`, `status` is optional here.)
G2.2: A spec MUST state a `status` when it is not `active`. A status is one of `draft`, `active`, `superseded`. A `superseded` spec names its successor.
G2.3: A spec SHOULD stay within 200 lines. A longer concern SHOULD be split into modules.
G2.4: A spec MUST state each fact exactly once. A spec references a fact by name. A spec MUST NOT restate a fact from another spec.
G2.5: A definition reads: "A `<name>` is `<a>`. It is responsible for `<duty>`. It consists of `<a>`, `<b>`, `<c>`. It relates to `<m>`."
G2.6: A definition in `consists of` names entities only. The details of a component belong in the definition of the component.
G2.7: A dependency reads: "`<name>` depends on `<name>` because `<one fact>`."

## Module G3: Language

G3.1: A sentence states one fact. A sentence MUST NOT join two independent facts with "and". A sentence MAY use "and" inside a list.
G3.2: A spec uses simple English. A sentence SHOULD stay within 25 words.
G3.3: A spec uses present tense and active voice.
G3.4: A requirement MUST be testable. A statement without an observable outcome is not a requirement.
G3.5: A spec MUST NOT contain anecdotal evidence. A spec MAY state rationale, marked with "Rationale:".
G3.6: A spec MUST NOT use hedging words. Banned words: "might", "maybe", "probably", "somehow", "etc.", "thing", "stuff".
G3.7: A spec defines a term before it uses the term.
G3.8: A spec marks a literal, an identifier, an anchor, and a format with code style (backticks).
G3.9: A spec states a quantity as a number with a unit. A date uses ISO 8601.
G3.10: A prohibition uses MUST NOT. A spec MUST NOT use double negation or a soft prohibition. Banned forms: "should avoid", "it is not allowed", "cannot be".
G3.11: A spec MUST NOT use Latin abbreviations. Banned forms: "e.g.", "i.e.", "etc.", "vs.". Use "for example", "that is", "and so on", "in contrast to". (Industry acronyms are governed by G1.1, not by this rule.)
G3.12: An example is non-normative. An example MUST be marked with "Example:". An example MUST NOT use an RFC 2119 keyword.
G3.13: A spec quantifies. Banned vague words: "some", "several", "few", "many", "fast", "slow", "large", "small", "user-friendly", "efficient".
G3.14: A spec uses the lowercase words "may" and "should" only outside requirements. The RFC 2119 keywords are uppercase.

## Module G4: Requirements

G4.1: A requirement uses one RFC 2119 keyword. A requirement states who MUST do what.
G4.2: A requirement MUST NOT be compound. A sentence with two RFC 2119 keywords states two requirements and MUST be split.
G4.3: A requirement SHOULD be verifiable by a test, a lint rule, or a named reviewer check. Link the verifying test in `docs/test-matrix.md`.

## Module G5: Process

G5.1: A spec change that adds or renames a named thing MUST update the glossary (if present) in the same change.
G5.2: `spec/README.md` MUST list every spec file.
G5.3: A review of a spec checks completeness, testability, and conformity with G1 to G6.
G5.4: A violated rule MUST be fixed or recorded as an accepted exception in the spec's status.
G5.5: This document SHOULD be revised after every ten new specs. The revision removes rules that add no value.
G5.6: A requirement or value stated in the spec MUST NOT be restated in another document. Other documents reference its anchor (see [doc-ownership.md](doc-ownership.md)).

## Module G6: References

G6.1: An anchor is a stable identifier created with the element. An anchor MUST NOT be renamed or reused. A rename of a named thing changes the speaking name, not the anchor.
G6.2: Sections, requirements, definitions and open questions carry anchors. A reference to an unanchored sentence is a spec error; promote the fact to a requirement or a definition.
G6.3: All anchors share the grammar `<KIND>-<SPEC-NAME>-<NN>` with `<KIND>` one of `S`, `REQ`, `D`: a section anchor uses `S-<SPEC-NAME>-<NN>`, a requirement anchor `REQ-<SPEC-NAME>-<NN>`, a decision anchor `D-<SPEC-NAME>-<NN>`. In this repository `<SPEC-NAME>` is `SEQ`.
G6.4: A reference states an anchor and a spec name, for example "see `REQ-SEQ-900003` in `Transport`". A reference MUST NOT use a paragraph, line, or page number.
G6.5: A reference MUST resolve to an existing anchor. A dangling reference is a spec error.
G6.6: A superseded spec MUST forward its anchors to the successor.

## Appendix A: Lintable Rules

| Rule | Check | Severity |
| --- | --- | --- |
| G1.4, G1.6 | Name resolution against glossary | error |
| G2.3 | Line count per spec | warning |
| G3.1 | "and" outside a list | warning |
| G3.2 | Word count per sentence | warning |
| G3.6 | Banned word list | error |
| G3.8 | Backticks around identifiers and formats | warning |
| G3.9 | Number-with-unit regex, ISO 8601 date regex | error |
| G3.11 | Latin abbreviation list | error |
| G3.12 | Example marker present when "Example" appears | warning |
| G3.13 | Vague word list | warning |
| G3.14 | Lowercase "may"/"should" in requirements | warning |
| G4.2 | More than one RFC 2119 keyword per sentence | warning |
| G6.3 | Anchor format regex | error |
| G6.5 | Reference resolution against anchor registry | error |

Human review only: G1.1, G1.2, G1.5, G2.4, G2.5, G2.7, G3.4, G3.5, G3.10, G4.1, G4.3, G6.1, G6.2, G6.6, and all of G5.

The anchor check `scripts/check_anchors.py` enforces G6.3 (anchor format), G1.6/G6.1 (uniqueness) and G6.5 (reference resolution) for the `S-SEQ-NN`, `REQ-SEQ-NN` and `D-SEQ-NN` anchors. The remaining lintable rules have no linter yet.
