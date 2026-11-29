# GitHub Copilot Hooks for Documentation Injection

This directory contains hooks that automatically inject relevant project documentation into GitHub Copilot agent sessions.

## Purpose

To improve token efficiency and AI agent effectiveness by:
- Injecting documentation context automatically at session start
- Providing relevant docs based on user prompts
- Reducing the need for manual prompt engineering

## Hooks Configured

### 1. `sessionStart` Hook
- **Scripts**: `scripts/inject-docs.sh` (Bash), `scripts/inject-docs.ps1` (Windows PowerShell)
- **Trigger**: At the start of every Copilot session
- **Action**: Injects the Table of Contents from the specification and the module map (quick reference for modules M01–M28)
- **Output**: Specification TOC, module map and navigation hints

### 2. `userPromptTransformed` Hook
- **Scripts**: `scripts/inject-contextual-docs.sh` (Bash), `scripts/inject-contextual-docs.ps1` (Windows PowerShell)
- **Trigger**: After a submitted prompt is transformed for the model
- **Action**: Dynamically injects relevant documentation based on whole-word keyword matching in the prompt
- **Output**: The unchanged transformed prompt plus matching module-map rows and documentation pointers (up to 8000 characters); empty object when nothing matches
- **Behavior**: Matches keywords to architecture sections (M01–M28, threading, build, test, design decisions) and specific spec documents
- **Persistence**: The augmented model-facing prompt is saved in session history and replayed on resume.

## Keyword Mapping

The shared routing map in `scripts/contextual-doc-topics.tsv` is the single source of
truth for topic patterns, documentation paths and injected hints. Both platform
scripts read it; module IDs M01-M28 are matched separately against `docs/module-map.md`.

## Injection Scope

| Hook result | Injected context |
|---|---|
| Session start | Specification TOC, module map and navigation hints |
| Matching prompt | Matching module-map rows and file pointers, capped at 8000 characters |
| No matching topic | `{}` (no additional context) |

## Requirements

- Bash hooks require `jq`; local Windows hooks require PowerShell 7 or later (`pwsh`).
- Cloud agents load repository hooks from the default branch and run in Linux at `/workspace`.
- Local Copilot sessions can use uncommitted repository-level hook configuration.

## Testing

Test locally with Copilot CLI:

```bash
# Test sessionStart hook
echo '{}' | ./scripts/inject-docs.sh | jq .

# Test userPromptTransformed hook with a prompt
echo '{"prompt": "How do sequencer lanes work?", "transformedPrompt": "How do sequencer lanes work?"}' | ./scripts/inject-contextual-docs.sh | jq .

# Test the hooks on Windows with PowerShell 7
pwsh -NoLogo -NoProfile -NonInteractive -File ./scripts/inject-docs.ps1 | ConvertFrom-Json
'{"prompt":"How do solo and mute work?","transformedPrompt":"How do solo and mute work?"}' | pwsh -NoLogo -NoProfile -NonInteractive -File ./scripts/inject-contextual-docs.ps1 | ConvertFrom-Json
```

For regression checks, run `pwsh -NoProfile -File ./tests/hooks/ContextualDocHooksTests.ps1`
and, with Bash and `jq` available, repeat with `-Platform Bash`.

## Cloud Agent Compatibility

Cloud agents use the `bash` configuration field and run in an ephemeral Linux sandbox.
The hooks reference documents `userPromptTransformed` as firing for cloud agents;
verify its output is consumed in the target cloud environment before relying on it.

On local Windows, Copilot CLI selects the `powershell` field. The scripts use `pwsh`
and do not require `jq` on that platform. Runtime integration has not been verified.

## Files

- `.github/hooks/doc-injection.json` - Hook configuration
- `scripts/inject-docs.sh` - Session start injection script
- `scripts/inject-docs.ps1` - Windows session start injection script
- `scripts/inject-contextual-docs.sh` - Dynamic prompt-based injection script
- `scripts/inject-contextual-docs.ps1` - Windows dynamic prompt-based injection script
- `scripts/contextual-doc-topics.tsv` - Shared prompt-to-documentation routing rules

## References

- [GitHub Copilot Hooks Documentation](https://docs.github.com/en/copilot/how-tos/copilot-on-github/customize-copilot/customize-cloud-agent/use-hooks)
- [Hooks Reference](https://docs.github.com/en/copilot/reference/hooks-reference)
