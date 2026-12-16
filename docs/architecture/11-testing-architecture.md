# phu-sequential — Architecture — 11-testing-architecture.md

## S-SEQ-1000011: Testing architecture (S-SEQ-18)

- `SequentialCoreTests` (Catch2, no JUCE) — one file per module `tests/core/<Module>Tests.cpp`; scenario tests via `tests/support/ScenarioRunner`:
  ```cpp
  namespace phu::tests {
  struct ScenarioBlock { int numSamples; arpeggiator::TransportInfo transport; bool bypassed = false;
                         std::vector<sequencing::MidiEvent> events; std::optional<arpeggiator::SequencerConfiguration> configuration;
                         std::optional<arpeggiator::PatternSnapshot> patterns; };
  struct RecordedEvent { std::int64_t absoluteSample; sequencing::MidiEvent event; };
  class ScenarioRunner {     // owns SequencerCore + OutputEventBuffer; sample rate default 48000
  public:
      explicit ScenarioRunner(double sampleRate = 48000.0);
      void run(const ScenarioBlock&);                                  // calls setPatterns/processBlock
      // Convenience: playing blocks of fixed size at constant tempo from a start beat.
      void play(Beats startBeat, double bpm, int blockSize, int blockCount, std::span<const sequencing::MidiEvent> eventsAtAbsoluteSamples = {});
      [[nodiscard]] const std::vector<RecordedEvent>& output() const noexcept;
      [[nodiscard]] arpeggiator::PlaybackStatus status() const noexcept;
  };
  }
  ```
- Invariant checks run after every scenario: every Note-On has exactly one later Note-Off for the same (channel, pitch) by the end of a stop/bypass flush (S-SEQ-903); output offsets non-decreasing; `AllocationGuard` count 0 inside `processBlock`.
- Tags: `[REQ-SEQ-<NN>]` from `docs/test-matrix.md` (#3) plus module tag `[M14]`.
- Core scenario tests include: backward swing (examples of S-SEQ-303 M03, project-relative entry before/on/after effective starts through S-SEQ-1000403 item 6 and S-SEQ-502 step 4.2, lane-cycle wrap, pending change between `e_k` and `g_k`), swing sampling time (D-SEQ-50), revisioned discard vs concurrent edit (D-SEQ-32), stop/discontinuity releasing pass-through voices (D-SEQ-17), same-offset pieces (D-SEQ-51; incl. a due voice end at offset 0 while an earlier lane start is suppressed), `numSamples == 0` (D-SEQ-53), core output partition (Note-Ons refused only while 2048 Note-Off slots would not stay free, D-SEQ-30).
- D-SEQ-70 acceptance spans M13 interval/candidate selection, M14 lifecycle/rendezvous tests, M17 scenarios and the M19 block adapter. Coverage and remaining scenarios are indexed in `docs/test-matrix.md`. Expected step identities, absolute onset samples and paired gate deadlines come from independently enumerated musical grids, not the production selection helper. Coverage includes a non-bar-dividing cycle, a nonuniform text grid, configured input restarts before the first projected step and rendezvous crossing a tempo boundary.
- Historical M28 replay equality establishes reproduction of the captured defect, not acceptance of the fix. For the D-SEQ-70 capture-derived cases, compare new output against the musical-grid oracle while preserving recorded host timing and input; the recorded defective output remains diagnostic evidence. The checked-in regressions use deterministic fixtures without a dependency on a user's trace path.
- `SequentialAdapterTests` (Catch2 + JUCE modules, no plugin wrapper): MIDI conversion (chunk cutting between offset groups, oversized same-offset group, > 16384 events per host block, raw non-note/SysEx copy and ordering, output overflow policy: generated Note-Offs never dropped when raw release input and raw/Note-On traffic fill the scratch, exact refusal thresholds 114 412 / 114 460, suppressed Note-Off after a refused Note-On; host copy: no `swapWith`, 0 allocations into a host buffer with sufficient storage, exactly 1 growth into a small one and 0 afterwards; consecutive zero-sample blocks: cumulative deferral, release subsumption, eviction of the oldest non-release entry, counts), atomic state application (D-SEQ-52; out-of-order APVTS callbacks: a stale generation returns early, `parametersSyncedGeneration_` never decreases), parameter layout (IDs, ranges, defaults = S-SEQ-20), state round-trip/migration/fallback fixtures, factory presets load cleanly (skipped when `PHU_HAS_FACTORY_PRESETS=0`).
- M25–M27 are core tests (`UndoManagerTests`, `LaneStateTests`, `LaneCommandTests`) using an in-memory `LaneStateAccess` fake; `LaneState` ValueTree round trip in `SequentialAdapterTests` (`StateTests.cpp`).
- pluginval in CI (S-SEQ-15) for the built plugin.

---

