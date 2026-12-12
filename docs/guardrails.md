# Guardrails for phu-sequential

> **Reference only.** This is an index of configured mechanisms, not a source of project requirements. Consult the linked owners for current details.

## AI Guardrails (Copilot Instructions)

- [Copilot instructions](../.github/copilot-instructions.md) provide repository-wide agent guidance.
- [C++ instructions](../.github/instructions/cpp.instructions.md) apply to C++ files.
- [Copilot hooks](../.github/hooks/README.md) describe context injection and its environment limitations. The hook configuration is in [doc-injection.json](../.github/hooks/doc-injection.json).

Instructions and injected context guide agents; they do not prove compliance.

## Documentation Guardrails

- [Spec writing guardrails](spec-writing-guardrails.md) apply to new and edited spec text.
- [Design writing guardrail](design-writing-guardrail.md) applies to new and edited architecture text.
- [Documentation ownership](doc-ownership.md) identifies the owner of each kind of fact and describes the single-source check.

The [documentation check](../scripts/check_doc_single_source.cmake) detects selected duplicate text and keywords; it does not compare design code examples with implementation. Spec and design writing have no dedicated linter; review is required.

## Static Analysis Guardrails

[Compiler flags](../cmake/compiler_flags.cmake) provide optional strict warnings. They are disabled by default.

The [Catch2 check](../scripts/check_catch2_string_view.cmake) detects specified `string_view` assertion patterns and non-ASCII test names. It runs during test configuration and in the build workflows; see [tests/CMakeLists.txt](../tests/CMakeLists.txt) and [build.yml](../.github/workflows/build.yml).

## Dynamic Analysis Guardrails

[Compiler flags](../cmake/compiler_flags.cmake) provide optional sanitizer and coverage instrumentation. [CMakePresets.json](../CMakePresets.json) contains corresponding presets.

The reusable build workflows can run pluginval when requested. The [build dispatcher](../.github/workflows/build.yml) enables it on Windows and macOS; Linux leaves it disabled. See the [Linux](../.github/workflows/build-linux.yml), [macOS](../.github/workflows/build-macos.yml), and [Windows](../.github/workflows/build-windows-vst3.yml) workflows for conditions and validation settings.

## Build System Guardrails

[CMakePresets.json](../CMakePresets.json) defines the build presets. [README.md](../README.md) describes local build and test commands.

## Runtime Guardrails

Runtime constraints and validation behavior are owned by the [specification](../spec/README.md). The [architecture](README.md) describes how modules implement them.

## Testing Guardrails

[tests/CMakeLists.txt](../tests/CMakeLists.txt) defines the core and adapter test targets. [AllocationGuard](../tests/support/AllocationGuard.h) checks allocations in selected test scopes. [ScenarioRunner](../tests/support/ScenarioRunner.h) supports core scenario tests. The [test matrix](test-matrix.md) maps requirements to test intent.

## CI/CD Guardrails

The [build dispatcher](../.github/workflows/build.yml) invokes platform workflows for builds and tests. Those workflows run the documentation and Catch2 checks before configuration. The [release workflow](../.github/workflows/release.yml) invokes the reusable build workflows with its own inputs.

Workflow configuration does not establish which checks are required by branch protection. Repository settings determine that separately.

## Code Review Guardrails

Review against the [specification](../spec/README.md), [architecture](README.md), and applicable writing guardrails. CI checks do not replace review of design intent, traceability, or code-to-document consistency.

## Git Hooks

Copilot hooks are separate from Git pre-commit or pre-push hooks. Local Git hooks depend on each checkout.

The [Catch2](../.github/hooks/catch2-string-view-guard.json) and [documentation](../.github/hooks/doc-single-source-guard.json) post-tool hooks report failures to the agent when CMake is available. They do not block the tool call and skip the check when CMake is unavailable.

## Recommended Additional Guardrails

These are candidates, not configured checks:

- A spec-writing linter for the checks listed in [spec-writing-guardrails.md](spec-writing-guardrails.md#appendix-a-lintable-rules).
- Design-writing checks for rules that can be validated without prescribing implementation details.
- Automated checks for source/design drift where an exact correspondence is intended.

## Historical Material

[COPILOT_GUARDRAILS_SUMMARY.md](../.github/COPILOT_GUARDRAILS_SUMMARY.md) is a historical report. Its status claims and proposals are not current configuration.
