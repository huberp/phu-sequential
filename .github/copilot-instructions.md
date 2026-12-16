# Copilot Instructions for phu-sequential

VST3 MIDI arpeggiator sequencer (C++20, JUCE only in `src/`, Catch2 v3 tests).

## Rules for every change

1. **Spec first**: [spec/README.md](../spec/README.md) is the source of truth for behavior (cited as `S-SEQ-<NN>` and `REQ-SEQ-<NN>`). It wins over every other document. If the spec is silent, follow [docs/README.md](../docs/README.md) and the design decisions (`D-SEQ-<NN>`). Stop and ask the user only when (a) the spec and docs give no answer and (b) the choice changes observable plugin behavior, a public interface, or a module boundary. Choices with no observable or interface impact (internal data structures, private helper names, local algorithms) are yours to make; note them in one line in your summary. Do not edit `spec/README.md` unless asked.
2. **Architecture**: [docs/README.md](../docs/README.md) defines layout, target names, namespaces and module interfaces (modules `M01`–`M28`).
3. **Report deviations**: Do not introduce deviations from the spec or architecture. If you notice a pre-existing deviation outside your change, mention it briefly in one line but do not fix it unless asked.
4. **Keep docs in sync**: if you change names, interfaces or module organization, update [docs/README.md](../docs/README.md) (and `docs/module-map.md` if files/tests move) in the same commit.
5. C++/JUCE rules (RT safety, namespaces, Catch2 pitfalls): `.github/instructions/cpp.instructions.md` (auto-applied to C++ files).
6. All code, tests and scripts must work on every CI platform (Windows x64, Linux x64/arm64, macOS x64/arm64): CMake-native/cross-platform mechanisms only. See `.github/workflows/`.
7. Add compact inline documentation for all public functions and classes. Add references to the relevant spec sections where applicable.
8. Keep `scripts/contextual-doc-topics.tsv` aligned with recurring prompt topics and their documentation. Update it when adding, moving or renaming specs/architecture docs, or when recent tasks expose missing topic coverage; both contextual injection scripts consume this shared map.
9. **Spec writing style**: when adding or editing text under `spec/`, follow [docs/spec-writing-guardrails.md](../docs/spec-writing-guardrails.md) (testable single-keyword requirements, no hedging/vague words, state each fact once, stable `REQ-` anchors; widely known acronyms such as MIDI/VST3 are fine, self-invented abbreviations are not). Do not rewrite untouched spec text.

10. **Single source of truth**: every fact has one owner document ([docs/doc-ownership.md](../docs/doc-ownership.md)). Rules, ranges and defaults live in `spec/`; architecture, decisions and the test matrix reference them by anchor and never restate them or use `MUST`/`SHALL`/`SHOULD`. Lane parameters are declared once in `src/LaneParameterTable.h`. Check with `cmake -P scripts/check_doc_single_source.cmake` (also a post-tool hook and CI step).
11. **Design writing**: when adding or editing architecture text, follow [docs/design-writing-guardrail.md](../docs/design-writing-guardrail.md). Apply its clarification rules when implementing from the spec and design.

## Navigate cheaply (do NOT read whole docs)

The README files are small TOCs (~2.3–2.7 KB); the architecture and spec sub-docs are large. Read only what you need:

1. Open `docs/module-map.md` (~9 KB) — one row per module: architecture heading, source files, tests, spec anchors, decisions `D-SEQ-<NN>`, dependencies. This is injected at session start and is the main navigation entry point.
2. Find the section by heading, then read only that range:
   `grep -n 'S-SEQ-1000403:' docs/architecture/04-arpeggiator-modules.md` → `view` with `view_range`.
3. Spec sections: `grep -n '^## ' spec/*.md`; test requirements: `grep -n '| S-SEQ-9 |' docs/test-matrix.md` (~34 KB; rows grouped by spec section anchor).
4. Decisions: `grep -n 'D-SEQ-14' docs/architecture/10-design-decisions.md` (index in architecture S-SEQ-1000010).
5. Per-directory orientation: `lib/sequencing/README.md`, `lib/arpeggiator/README.md`, `src/README.md`, `tests/README.md`.

`.github/COPILOT_GUARDRAILS_SUMMARY.md` and `docs/guardrails.md` are background reference only; read them only when changing CI, hooks or static analysis.

## Build and test (Linux x64)

```bash
cmake --preset linux-x64-vst3-release
cmake --build --preset linux-x64-vst3-release-build --target SequentialCoreTests   # core tests only (skips plugin)
ctest --test-dir build/linux-x64-vst3-release --output-on-failure                  # all tests (no ctest presets exist)
ctest --test-dir build/linux-x64-vst3-release -R "S-SEQ-4"                           # subset by test name/tag regex
cmake -P scripts/check_catch2_string_view.cmake        # Catch2 guard (also runs as a post-tool hook)
```

macOS/Windows presets: see `README.md`.

## Recommended workflow for a module issue

Tests first, then header/skeleton, then implementation (TDD). Follow this order strictly to ensure proper test coverage and adherence to the spec. Tick the module's `todo` rows in `docs/test-matrix.md` in the same PR.

## Layout

`lib/sequencing/` (reusable core, `phu::sequencing`) → `lib/arpeggiator/` (`phu::arpeggiator`) → `src/` (JUCE adapter, `phu::plugin`). `tests/core`, `tests/support`. `docs/`, `spec/`, `cmake/`, `.github/workflows/`.
