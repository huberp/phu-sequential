# phu-sequential — Architecture

**Directory layout, targets, namespaces, interfaces.** Source of truth for implementation.
If this document and the spec disagree, **the spec wins** (see [spec/README.md](../spec/README.md)).

This document has been split into focused sub-documents for better token efficiency and navigation.

## Quick Navigation

Use `docs/module-map.md` for token-efficient module lookup.

Documentation ownership (which document owns which fact, duplicate check): [doc-ownership.md](doc-ownership.md).

End-user documentation lives in [USER_GUIDE.md](USER_GUIDE.md) (rendered to `USER_GUIDE.pdf` for release zips; keep it ASCII/emoji-free for the PDF build).

### Core Structure

| Section | Document | Description | Size |
|---------|----------|-------------|------|
| S-SEQ-1 | [Layers & Dependencies](architecture/01-layers-and-dependencies.md) | Layers, directories, namespaces, targets, dependency graph | ~7.5 KB |
| S-SEQ-2 | [Units & Data Types](architecture/02-units-and-types.md) | Units, numeric types, core data types | ~2.8 KB |
| S-SEQ-3 | [Sequencing Modules](architecture/03-sequencing-modules.md) | M01-M11, M18, M25 (lib/sequencing) | ~36 KB |
| S-SEQ-4 | [Arpeggiator Modules](architecture/04-arpeggiator-modules.md) | M12-M17, M26-M27 (lib/arpeggiator); project-referenced startup (D-SEQ-70) | |
| S-SEQ-5 | [Per-Block Flow](architecture/05-per-block-flow.md) | SequencerCore::processBlock flow | ~10.6 KB |
| S-SEQ-6 | [JUCE Adapter](architecture/06-juce-adapter.md) | M19-M24, adapter part of M26-M27, M28 (src/) | ~39 KB |

### Cross-Cutting Concerns

| Section | Document | Description | Size |
|---------|----------|-------------|------|
| S-SEQ-7 | [Threading Model](architecture/07-threading.md) | Threading model (S-SEQ-17) | ~5.3 KB |
| S-SEQ-8 | [Build Decisions](architecture/08-build-decisions.md) | Build/CMake/CI (S-SEQ-15) — D-SEQ-38 | ~6.4 KB |
| S-SEQ-9 | [Issue → Module Map](architecture/09-issue-to-module-map.md) | Issue to module mapping | ~2.7 KB |

### Reference

| Section | Document | Description | Size |
|---------|----------|-------------|------|
| S-SEQ-10 | [Design Decisions](architecture/10-design-decisions.md) | D-SEQ-1 through D-SEQ-70 index | |
| S-SEQ-11 | [Testing Architecture](architecture/11-testing-architecture.md) | Testing architecture (S-SEQ-18) | ~3.4 KB |
| S-SEQ-12 | [Spec Ambiguities](architecture/12-spec-ambiguities.md) | A-n ambiguities | ~9.7 KB |
| S-SEQ-13 | [Installer Design](architecture/13-installers.md) | Planned reusable packaging and release design (spec S-SEQ-25) | |
| — | [Spec Writing Guardrails](spec-writing-guardrails.md) | Writing-style rules for new/edited spec text | ~8 KB |
| — | [Design Writing Guardrail](design-writing-guardrail.md) | Risk-based detail, spec-to-design traceability, and implementation alignment | |
| — | [Guardrails Overview](guardrails.md) | Configured checks, agent guidance, and proposed additions | |

---

## For AI Agents

Load individual files by topic instead of the 170KB monolith to save tokens. Examples:

```bash
# For module M14 (LaneEngine):
cat docs/architecture/04-arpeggiator-modules.md

# For threading questions:
cat docs/architecture/07-threading.md

# For build/CI questions:
cat docs/architecture/08-build-decisions.md
```

## Backward Compatibility

All section citations (e.g., "S-SEQ-301", "S-SEQ-403") in other documents remain valid. They refer to the same content, now located in the appropriate sub-document.

The original `docs/architecture.md` file is maintained as a redirect for backward compatibility.

---

**Note:** See `spec/README.md` for the specification (source of truth for behavior).
