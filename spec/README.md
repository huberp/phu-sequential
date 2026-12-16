# ARP Plugin Specification v2

**Source of truth for behavior.** If this document and architecture disagree, **the spec wins**.

This document has been split into focused sub-documents for better token efficiency and navigation. Each file covers a specific aspect of the specification.

## Table of Contents

| Section | Document | Description |
|---------|----------|-------------|
| S-SEQ-1–S-SEQ-2 | [Overview](01-overview.md) | Overview, Plugin Format and Category |
| S-SEQ-3 | [Input Processing](02-input-processing.md) | Chord definition, channel filter, pass-through, sorting |
| S-SEQ-4 | [Sequencer Lanes](03-sequencer-lanes.md) | Lane configuration, chord-follow, channel mode, latch, solo, lane name and display order, lane restart (S-SEQ-409) |
| S-SEQ-5 | [Timing](04-timing.md) | Base timing, custom grid (text grid), step count |
| S-SEQ-6 | [Steps](05-steps.md) | Step on/off, gate parameter |
| S-SEQ-7 | [Velocity](06-velocity.md) | Velocity modes, clamping, sampling |
| S-SEQ-8 | [Output Routing](07-output-routing.md) | Output channel, transpose, voice tracking |
| S-SEQ-9 | [Voice Management](08-voice-management.md) | Voice tracking, release behavior, guaranteed Note-Offs, voice limit |
| S-SEQ-10 | [Transport](09-transport.md) | Transport and synchronization |
| S-SEQ-11 | [Live Changes](10-live-changes.md) | Glitch-free changes during playback |
| S-SEQ-12 | [Parameters](11-parameters.md) | Automatable parameters, non-automatable state |
| S-SEQ-13 | [State and Presets](12-state-presets.md) | VST3 state, presets, versioning |
| S-SEQ-14 | [UI](13-ui.md) | Editor layout, controls, visualization, donation support (S-SEQ-1401) |
| S-SEQ-15–S-SEQ-16 | [Implementation](14-implementation.md) | Implementation and tooling, architecture layers |
| S-SEQ-17 | [Robustness](15-robustness.md) | Real-time constraints, validation |
| S-SEQ-18 | [Testability](16-testability.md) | Unit tests, edge cases |
| S-SEQ-19 | [Code Style](17-code-style.md) | Coding conventions |
| S-SEQ-20 | [Initial State](18-initial-state.md) | Default values for all parameters |
| S-SEQ-21 | [Bypass](19-bypass.md) | Host bypass behavior |
| S-SEQ-22 | [Lane State Management](20-lane-state-management.md) | LaneState as canonical representation, serialization, copy semantics |
| S-SEQ-23 | [Command and Undo Infrastructure](21-command-undo-infrastructure.md) | Command pattern, undo manager, reusability |
| S-SEQ-24 | [Lane Commands](22-lane-commands.md) | Step manipulation, pattern generation, configuration, clipboard and lane order commands |
| S-SEQ-25 | [Installers](23-installers.md) | Cross-platform packaging, dependencies, installation and releases |

---

**Note:** Anchors use the grammar `<KIND>-SEQ-<NN>` (`S` section, `REQ` requirement, `D` decision). A section `a.b` has the number `a*100+b`, a section `a.b.c` has `a*10000+b*100+c`. A requirement `REQ-SEQ-<NN>` has the number `section*10000 + subsection*100 + item`.

**Navigation tip:** Use `grep -n '^## ' spec/*.md` to find sections, or load individual files by topic for token efficiency.
