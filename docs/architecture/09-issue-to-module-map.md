# phu-sequential — Architecture — 09-issue-to-module-map.md

## S-SEQ-1000009: Issue → module mapping

| Issue | Implements | Files | Sections here |
|---|---|---|---|
| #2 | this document | `docs/architecture.md` | all |
| #3 | test matrix (spec rule → scenario → owning module M01–M24, tags `[REQ-SEQ-NN]`) | `docs/test-matrix.md` | S-SEQ-1000102, S-SEQ-1000011, S-SEQ-1000012 |
| #4 | build system, plugin target skeleton, CI, empty test target | root `CMakeLists.txt`, `CMakePresets.json`, `cmake/*`, `lib/CMakeLists.txt`, `src/CMakeLists.txt`, `tests/CMakeLists.txt`, `.github/workflows/*`, `scripts/*` | S-SEQ-1000008 |
| #5 | M01, M02, M03, M04 | `lib/sequencing/Constants.h`, `MusicalTime.h`, `NoteValues.h`, `StepTiming.*`, `SampleConversion.h` | S-SEQ-1000301–S-SEQ-1000304 |
| #6 | M05 | `lib/sequencing/TextGridParser.*` | S-SEQ-1000305 |
| #7 | M06 (`MidiEvent`), M07, M08 | `MidiEvent.h`, `HeldNoteTracker.*`, `sources/*` | S-SEQ-1000306–S-SEQ-1000308 |
| #8 | M09, M10 | `velocity/*`, `StepData.*` | S-SEQ-1000309, S-SEQ-1000310 |
| #9 | M06 (`OutputEventBuffer`), M11 | `OutputEventBuffer.*`, `VoiceRegistry.*` | S-SEQ-1000306, S-SEQ-1000311 |
| #10 | M12, M13, M14 | `lib/arpeggiator/LaneConfiguration.*`, `BlockClock.h`, `LanePosition.*`, `LaneEngine.*` | S-SEQ-1000401–S-SEQ-1000403 |
| #11 | M15, M16, M17, test support | `TransportTracker.*`, `PassThroughFilter.*`, `BlockTypes.h`, `SequencerConfiguration.*`, `SequencerCore.*`, `tests/support/*` | S-SEQ-1000404–S-SEQ-1000406, S-SEQ-1000005, S-SEQ-1000703 |
| #12 | M18, M19 (with temporary `defaultSequencerConfiguration()` until #13), M21 stub | `TripleBuffer.h`, `src/PluginProcessor.*`, `MidiConversion.*`, `HostTransport.*`, `PlaybackStatus.h` (re-export of the core type), stub `src/PatternStore.h/.cpp` (S-SEQ-1000603), `SequentialAdapterTests` target | S-SEQ-1000312, S-SEQ-1000601, S-SEQ-1000603, S-SEQ-1000007 |
| #13 | M20 (core + adapter) | `ParameterSnapshot.h`, `ConfigurationBuilder.*`, `src/ParameterIds.*`, `ParameterLayout.*`, `ParameterReader.*` | S-SEQ-1000407, S-SEQ-1000602 |
| #14 | M21 (core + adapter), M22 | `PatternDocument.*`, `src/PatternStore.*`, `StateSerializer.*`, `StateMigration.*`, `PresetManager.*` | S-SEQ-1000408, S-SEQ-1000603, S-SEQ-1000604 |
| #15 | M23 (core + adapter) | `DisplayScale.*`, `src/editor/*` | S-SEQ-1000409, S-SEQ-1000605 |
| #16 | M24 | `presets/factory/*.phuseq`, `presets/factory/README.md`, binary-data registration | S-SEQ-1000606 |

Notes: #12 creates `PatternStore` as a stub with exactly the API in S-SEQ-1000603 ("#12 stub vs #14": constructor publishing the default snapshot at revision 1, `audioSide()`, no-op `applyDiscardState`); it needs the core's `PatternSnapshot`/`StepDiscardState` types, which exist since #11. #14 keeps those signatures, replaces `PatternStore.cpp` and adds the mutators, `replaceDocument`, `copyDocument`, the mutex and the `ChangeBroadcaster` base. `PlaybackStatus` is defined in the core (M17); `src/PlaybackStatus.h` is an alias header for editor includes.

---

