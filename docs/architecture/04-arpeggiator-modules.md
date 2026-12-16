# phu-sequential — Architecture — 04-arpeggiator-modules.md

## S-SEQ-1000004: Plugin-specific core (`lib/arpeggiator`, namespace `phu::arpeggiator`)

### S-SEQ-1000401: M12 Lane configuration — `LaneConfiguration.h/.cpp` (#10)

```cpp
namespace phu::arpeggiator {
using namespace phu::sequencing; // (sketch only; real headers use qualified names)

enum class TimingSource : std::uint8_t { baseTiming = 0, textGrid = 1 };    // S-SEQ-502
inline constexpr int timingSourceCount = 2;
struct TimingSourceDefinition { std::string_view name; std::string_view persistenceKey; };
inline constexpr std::array<TimingSourceDefinition, timingSourceCount> timingSourceRegistry{{
    {"Base Timing", "baseTiming"}, {"Text Grid", "textGrid"}}};

// S-SEQ-409, D-SEQ-68. Enumerator values are persisted indices (host choice index); never renumber or reuse one.
// Registries (`restartModeRegistry`, `restartQuantizeRegistry`: {display name, persistenceKey}) follow the pattern of timingSourceRegistry.
enum class RestartMode : std::uint8_t { never = 0, chordChange = 1, laneNoteChange = 2, firstNote = 3 };   // 4 reserved: EveryNoteOn (not valid)
enum class RestartQuantize : std::uint8_t { immediate = 0, nextStep = 1 };   // 2 = nextBeat, 3 = nextBar reserved (not valid, D-SEQ-68)

// Host parameters of one lane (S-SEQ-12), already validated (see clampLaneParameters). Defaults = S-SEQ-20.
struct LaneParameters {
    bool mute = false;
    bool latch = false;
    InputMode inputMode = InputMode::chordFollow;
    int followIndex = constants::lanes::defaultFollowIndex;       // 0..15
    int followChannel = constants::lanes::defaultFollowChannel;   // 1..16
    int outputChannel = constants::lanes::defaultOutputChannel;   // 1..16
    int transpose = constants::lanes::defaultTranspose;           // -24..24
    int gatePercent = constants::lanes::defaultGatePercent;       // 1..200
    TimingSource timingSource = TimingSource::baseTiming;
    int baseTimingIndex = constants::timing::defaultBaseTimingIndex; // 0..5 into baseTimingRegistry
    Subdivision subdivision = Subdivision::straight;
    int swingPercent = constants::lanes::defaultSwingPercent;     // 0..100
    int stepCount = constants::lanes::defaultStepCount;           // 1..64 (base timing only)
    VelocityMode velocityMode = VelocityMode::incoming;
    friend constexpr bool operator==(const LaneParameters&, const LaneParameters&) noexcept = default;
    RestartMode restartMode = RestartMode::never;                 // S-SEQ-409, D-SEQ-68
    RestartQuantize restartQuantize = RestartQuantize::nextStep;  // S-SEQ-409, D-SEQ-68
};

struct GlobalParameters {                 // global host parameters (S-SEQ-302, S-SEQ-303, S-SEQ-12); used by M16 and M17
    bool thru = false;                                                      // S-SEQ-303, S-SEQ-20
    bool consume = true;                                                    // S-SEQ-303, S-SEQ-20
    int chordInputChannel = constants::lanes::defaultChordInputChannel;     // 1..16, S-SEQ-302
    friend constexpr bool operator==(const GlobalParameters&, const GlobalParameters&) noexcept = default;
};

// Non-parameter lane data the audio thread needs (S-SEQ-12, S-SEQ-13). Lane color is NOT here (UI/state only).
struct LanePattern {
    StepPattern steps;
    TextGrid appliedTextGrid;            // last valid grid (S-SEQ-503); entryCount 0 = none (D-SEQ-9)
    // Revisioned discard hand-off (D-SEQ-32): document revision of the last edit of each step slot
    // (PatternDocument::revision() at the time of the edit; 0 = never edited since load/default).
    std::array<std::uint64_t, constants::lanes::maximumStepCount> stepEditRevision{};
    // Highest core discard revision of this lane that the document has applied (see M14, D-SEQ-32).
    std::uint32_t acknowledgedDiscardRevision = 0;
    friend bool operator==(const LanePattern&, const LanePattern&) noexcept = default;
};

[[nodiscard]] LaneParameters clampLaneParameters(const LaneParameters&) noexcept;                // [RT] S-SEQ-17
// Grid of the ACTIVE timing source: base -> makeUniformGridLayout(baseTimingNoteLength(..), stepCount);
// textGrid -> makeGridLayout(appliedTextGrid.activeEntries()). Data-driven via a 2-entry function table.
[[nodiscard]] GridLayout makeActiveGridLayout(const LaneParameters&, const TextGrid& appliedTextGrid) noexcept; // [RT]
[[nodiscard]] int effectiveStepCount(const LaneParameters&, const TextGrid& appliedTextGrid) noexcept;          // [RT]
[[nodiscard]] SourceSelector makeSourceSelector(const LaneParameters&, int chordInputChannel) noexcept;        // [RT]
}
```

Change classes per field (S-SEQ-404, S-SEQ-406, S-SEQ-11), used by `LaneEngine::updateSettings`:

| Class | Fields | Takes effect |
|---|---|---|
| Immediate | `restartMode`, `restartQuantize` | at the block start where the new value is seen; a pending restart stays armed unless `restartMode` becomes `never` (D-SEQ-68) |
| Immediate | `mute`, `latch` | at the block start where the new value is seen (D-SEQ-21): mute on / latch on→off release lane voices and clear latch memory (S-SEQ-406) |
| Next step start — selector | `inputMode`, `followIndex`, `followChannel` | at the next step start (effective, i.e. swung, start, D-SEQ-12) (S-SEQ-404, S-SEQ-11); release of the committed source still stops immediately |
| Next step start — grid (D-SEQ-10) | `timingSource`, `baseTimingIndex`, `subdivision`, `stepCount`, `appliedTextGrid` | the derived `GridLayout` is compared; if different → pending; committed at the next step start with re-anchoring (S-SEQ-504, D-SEQ-11, D-SEQ-12) |
| At trigger (newly triggered notes) | `outputChannel`, `transpose`, `gatePercent`, `velocityMode`, step data | read when a step triggers (S-SEQ-11, S-SEQ-7) |
| At the preceding step start | `swingPercent` | read when the lane schedules the effective start of the following step, i.e. while processing the preceding step start (or at `startTransport`/`resynchronize`) — D-SEQ-50 |
| Global, immediate | `chordInputChannel` | chord redefined at block start; lanes re-classify their source (D-SEQ-24) |

### S-SEQ-1000402: M13 Block clock and lane position — `BlockClock.h`, `LanePosition.h/.cpp` (#10)

`BlockClock` owns the current call's beat/sample mapping, not the lane's musical origin. `LanePosition` supplies absolute grid-position math used by M14's startup and resynchronization scheduling (D-SEQ-70; spec S-SEQ-1001).

Illustrative sketch (existing interfaces; declarations are owned by the headers):

```cpp
namespace phu::arpeggiator {
struct BlockClock {                       // beat <-> sample mapping of the current block
    Beats blockStartBeat = 0;             // host playhead at sample 0
    Beats windowStartBeat = 0;            // first beat processed (D-SEQ-16; == blockStartBeat unless continuous jitter)
    Beats windowEndBeat = 0;              // exclusive: blockStartBeat + numSamples / samplesPerBeat
    double samplesPerBeat = 0;
    int numSamples = 0;
    [[nodiscard]] SampleOffset toSampleOffset(Beats beat) const noexcept;   // beatToSampleOffset(beat, blockStartBeat, ...)
    [[nodiscard]] Beats toBeat(SampleOffset offset) const noexcept;         // blockStartBeat + offset / samplesPerBeat
    [[nodiscard]] bool contains(Beats beat) const noexcept;                 // windowStartBeat <= beat < windowEndBeat
};

struct LanePosition {
    std::int64_t loopIndex;   // floor((playhead - phaseOffset) / loopLength)
    int stepIndex;            // step containing the playhead
    bool isAtStepStart;       // |playhead - start(stepIndex)| <= beatEpsilon
};
// S-SEQ-10: position = (playhead - phaseOffset) mod loopLength. Precondition: !layout.isEmpty().
[[nodiscard]] LanePosition derivePosition(Beats playheadBeat, Beats phaseOffsetBeat, const GridLayout&) noexcept;   // [RT]
// Absolute beat of a step start: phaseOffset + (loopIndex*loopLengthTicks + stepStartTicks[stepIndex]) / ticksPerBeat
[[nodiscard]] Beats stepStartBeat(Beats phaseOffsetBeat, std::int64_t loopIndex, int stepIndex, const GridLayout&) noexcept;
// S-SEQ-504 re-anchoring (D-SEQ-11): returns phaseOffset such that step `newStepIndex` of newLayout (loopIndex 0) starts at commitBeat.
[[nodiscard]] Beats reanchorPhaseOffset(Beats commitBeat, int newStepIndex, const GridLayout& newLayout) noexcept;
}
```

### S-SEQ-1000403: M14 Lane engine — `LaneEngine.h/.cpp` (#10)

One lane: commits pending changes at step boundaries, triggers notes, reacts to source changes. It owns no voices; it starts/ends them through `VoiceRegistry` with its `OwnerId` (= lane index).

**Implementation:** D-SEQ-70 is implemented in M13/M14 with unchanged public interfaces; acceptance coverage is indexed in the transport test matrix.

Illustrative sketch (lifecycle intent; exact declarations and private representation are owned by `LaneEngine.h`):

```cpp
namespace phu::arpeggiator {

struct LaneContext {                       // per-call services, all non-owning
    VoiceRegistry& voices;
    OutputEventBuffer& output;
    const HeldNoteTracker& heldNotes;
    const BlockClock& clock;
    int chordInputChannel;                 // current global value (D-SEQ-24)
};

struct LaneStatus {                        // published to the editor (M19 PlaybackStatus)
    int currentStepIndex = -1;             // step whose (effective) start was last passed; -1 = not running / no grid
    int activeStepCount = 0;               // committed grid
    bool isRunning = false;
    bool hasLatchedNote = false;
};

class LaneEngine {
public:
    explicit LaneEngine(OwnerId owner) noexcept;           // owner = lane index 0..7
    void reset() noexcept;                                  // S-SEQ-20 defaults, stopped, no latch memory, nothing pending

    // Once per block, AFTER transport_.update() built the BlockClock/LaneContext and BEFORE transport transitions
    // (S-SEQ-502 step 3 of this doc). `pattern` must stay valid until the next call (SequencerCore owns it; read-only).
    // Applies the change classes of 4.1 at clock.windowStartBeat / offset 0. Never resynchronizes itself: a
    // required resync (D-SEQ-9: committed layout empty -> non-empty) is only recorded (resynchronizeRequested()).
    void updateSettings(const LaneParameters&, const LanePattern& pattern, LaneContext&) noexcept;
    [[nodiscard]] bool resynchronizeRequested() const noexcept;   // cleared by startTransport/stop/resynchronize

    // Initialize transport-start phase and lifecycle state without enabling lane scheduling (D-SEQ-70).
    void anchorTransportStart(Beats playheadBeat) noexcept;
    // Initialize, select the first eligible effective start, and enable the lane timeline (item 6).
    void startTransport(Beats playheadBeat) noexcept;
    // Transport stop / bypass enter (S-SEQ-10, S-SEQ-21): lane voices are released by the caller (releaseAll, D-SEQ-17);
    // clear latch memory, commit all pending changes WITHOUT re-anchoring (D-SEQ-18), running = false. Phase offset kept.
    void stop(LaneContext&) noexcept;
    // Discontinuity (S-SEQ-10) / bypass exit (S-SEQ-21) / grid becoming non-empty (D-SEQ-9): if releaseVoices, release lane
    // voices at `offset`; commit pending WITHOUT re-anchoring (D-SEQ-19); derive position from playheadBeat;
    // Use item 6's effective-start selection with the retained phase; running = true.
    void resynchronize(Beats playheadBeat, SampleOffset offset, bool releaseVoices, LaneContext&) noexcept;

    // Restart (S-SEQ-409, D-SEQ-68). A restart is a second timeline event of the lane: nextTimelineBeat() returns
    // min(next step start, pending restart boundary); processNextTimelineEvent() runs whichever is due.
    // After each input event that changed held notes (and after a chord-channel change), at that event's offset.
    void onHeldNotesChanged(SampleOffset offset, LaneContext&) noexcept;

    [[nodiscard]] Beats nextTimelineBeat() const noexcept;  // effective start of the next step; +inf if none
    void processNextTimelineEvent(LaneContext&) noexcept;   // exactly one step start at nextTimelineBeat()
    [[nodiscard]] LaneStatus status() const noexcept;

    // Revisioned step-tail discard (D-SEQ-32). Called by SequencerCore::setPatterns with the new pattern: if
    // pattern.acknowledgedDiscardRevision >= discardRevision(), the mask is cleared.
    void onPatternAdopted(const LanePattern& pattern, std::uint64_t documentRevision) noexcept;
    [[nodiscard]] std::uint32_t discardRevision() const noexcept;     // number of committed decreases so far
    // Per slot: document revision of the snapshot the core held when the slot was discarded; 0 = not masked.
    [[nodiscard]] const std::array<std::uint64_t, constants::lanes::maximumStepCount>& discardMask() const noexcept;

private:
    OwnerId owner_;
    const LanePattern* pattern_ = nullptr;
    std::uint64_t currentDocumentRevision_ = 0;  // revision of the snapshot the core holds (set by SequencerCore)
    std::uint32_t discardRevision_ = 0;
    std::array<std::uint64_t, constants::lanes::maximumStepCount> discardedAtRevision_{};
    LaneParameters requested_{};                 // latest parameters
    SourceSelector committedSelector_{};
    GridLayout committedLayout_{}, requestedLayout_{};
    bool selectorPending_ = false, layoutPending_ = false, resynchronizeRequested_ = false;
    bool running_ = false;
    Beats phaseOffsetBeat_ = 0;
    struct NextStepStart { Beats effectiveBeat; std::int64_t loopIndex; int stepIndex; };
    NextStepStart nextStepStart_{};              // effective (swung) start, computed with the swing read at scheduling
    int currentStepIndex_ = -1;
    std::optional<SourceNote> lastObservedSource_;
    std::optional<SourceNote> latchMemory_;
    bool rendezvousPending_ = false;           // one source check at a restart point (D-SEQ-62)
    bool rendezvousDeferred_ = false;
    Beats rendezvousBeat_ = 0;                 // musical beat of the deferred step
    std::bitset<128> lastObservedPitches_;     // pitch set of the selected source (chord-follow: chord channel; channel mode: follow channel), RestartMode::chordChange (D-SEQ-68)
    std::optional<Beats> restartBoundaryBeat_; // pending restart (one at most); nullopt = none

    // Implementation-detail private helpers (not part of this sketch, no effect on the public
    // interface or persisted state): effectiveCommittedSelector folds the always-immediate (D-SEQ-24)
    // chordInputChannel into committedSelector_ for a selectSource call; commitPendingSelector /
    // commitPendingLayoutWithoutReanchor commit a pending change without the step-start re-anchor
    // (used by stop/resynchronize/updateSettings-while-stopped); recordDiscardIfDecrease applies
    // the D-SEQ-32 bookkeeping shared by every commit path; triggerStep/scheduleNextStepStart implement
    // behavior items 2 and 1.4 respectively.
};
}
```

Scheduling algorithm. Notation: `g_k` = unswung grid start of step *k*, `e_k` = effective start = `g_k − swingAdvanceBeats(len(k), k, swing, layout.swingApplies)` (D-SEQ-4); the lane has **one** timeline event per step, its *step start* at `e_k` (D-SEQ-12).

1. **Step start** of step *k* at `T = e_k` (`nextStepStart_`):
   1. If `layoutPending_`: let `k' = k mod newLayout.stepCount`; `phaseOffset = reanchorPhaseOffset(T, k', newLayout)` (grid start of k' := T); commit layout; k := k' (S-SEQ-504, D-SEQ-11). The re-anchored step starts at `T` and is not swung again. No step skipped or repeated. Every layout commit (here, in `stop`, `resynchronize`, or while stopped) with both layouts non-empty and `new.stepCount < old.stepCount` records a discard: `++discardRevision_`, `discardedAtRevision_[s] = currentDocumentRevision_` for all `s ≥ new.stepCount` (S-SEQ-504 "discarded", D-SEQ-32). If the new layout is empty: release lane voices at `T`, no further step starts (D-SEQ-9).
   2. If `selectorPending_`: commit selector; re-evaluate source; if it classifies as `released` and latch is off → release lane voices at `T` (D-SEQ-23).
   3. `currentStepIndex_ = k`; **trigger** (item 2) at `T`.
   4. Schedule the next step start: step k+1 (wrap → step 0 of loopIndex+1, never swung); `swing = requested_.swingPercent` **read now** (D-SEQ-50); `nextStepStart_.effectiveBeat = g_{k+1} − swingAdvanceBeats(len(k+1), k+1, swing, committedLayout_.swingApplies)`. Because the advance is ≤ len/2, `e_{k+1} > T`; it may lie in the current or a future block.
2. **Trigger** of step *k* at `T` (S-SEQ-404, S-SEQ-6, S-SEQ-7, S-SEQ-8):
   1. If muted → nothing.
   2. `note = selectSource(heldNotes, committedSelector_)`; if none and latch on → `latchMemory_`; if none → nothing (position still advances, S-SEQ-405).
   3. If latch on → `latchMemory_ = note`.
   4. Step data = `pattern_->steps.step(k)`, or `defaultStepData()` if masked: `discardedAtRevision_[k] != 0 && pattern_->stepEditRevision[k] <= discardedAtRevision_[k]` (D-SEQ-32). `k` is always < the committed step count, so slots beyond it are never read (I-1). If `!enabled` → nothing.
   5. `velocity = computeOutputVelocity(requested_.velocityMode, value[mode], note.velocity)`; none → nothing (S-SEQ-702).
   6. `pitch = note.pitch + transpose`; outside 0..127 → nothing (S-SEQ-8, no clamping).
   7. `voices.startVoice({owner_, outputChannel, pitch, velocity, T + gatedLengthBeats(len(k), gate)}, clock.toSampleOffset(T), output)`. For a rendezvous, item 7 supplies the explicit onset and gate-end clamp while `T` remains the original musical start.
3. **Source change** (`onHeldNotesChanged`): `current = selectSource(...)`; `change = classifySourceChange(lastObservedSource_, current)`; store. If not running → return. If latch on, not muted and `current` → `latchMemory_ = current` (D-SEQ-22). If `change == released` and latch off → `releaseOwner(owner_, offset)` (S-SEQ-404, S-SEQ-902) — immediately, also if the release falls between a swung step start `e_k` and its grid start `g_k` (the swung note belongs to step *k* and is released like any sounding lane note). `pitchChanged`/`started` → nothing now; adopted at the next step start (S-SEQ-402, S-SEQ-404, D-SEQ-13); a source appearing after `e_k` (even before `g_k`) waits for step k+1.
4. **updateSettings** (at block start, offset 0, after the clock is known): mute off→on: release lane voices, clear latch memory. latch on→off: release lane voices, clear latch memory (S-SEQ-406). latch off→on: `latchMemory_ = current source` if any. Selector differs from committed → pending (if not running: commit immediately, D-SEQ-18). Requested layout differs from committed → pending (if not running: commit immediately; if running and committed layout is empty: commit and set `resynchronizeRequested_`, executed by the core after the transport transition, D-SEQ-9, S-SEQ-502 step 4).
5. Muted lanes keep processing step starts (position runs, pending changes commit, S-SEQ-405).
6. **Transport entry and effective-start selection (D-SEQ-70)**:
   - **Phase ownership:** M14 initializes `phaseOffsetBeat_` from the project-origin definition in spec S-SEQ-1001 (`REQ-SEQ-900001`). `anchorTransportStart(p)` performs that initialization, clears pending input restarts and rendezvous state, and leaves scheduling disabled. A stale pre-stop candidate is not reused. The playhead argument is an entry position, not a phase value.
   - **Shared selection:** `startTransport(p)` and `resynchronize(p, ...)` use one effective-start selection path over the committed layout. Startup initializes phase first; resynchronization retains phase and commits pending settings without re-anchoring (D-SEQ-19). An empty layout produces no candidate; applying a layout later uses the existing D-SEQ-9 resynchronization path.
   - **Candidate search:** take the lower bound from spec `REQ-SEQ-900003` and S-SEQ-1002. Use M13 to locate the grid interval containing that bound, evaluate effective starts with the current scheduling-time swing (D-SEQ-50), and advance step/loop indices until the earliest eligible candidate is found. Preserve the candidate's actual step index and loop index. The containing-interval lookup uses ordered grid boundaries rather than nearest-tick rounding, which could skip a candidate just before a boundary. Candidate eligibility is checked in beats before M04's clamped sample conversion; a beat tolerance or clamping is not a way to admit an earlier step.
   - **Absolute scheduling:** candidates use `stepStartBeat` and `swingAdvanceBeats`, not accumulated durations or bar arithmetic. The search begins near the playhead rather than replaying elapsed project cycles; work is bounded by the fixed layout capacity. Subsequent scheduling uses item 1.4. This shares M13 math between entry paths while preserving the distinct phase lifecycle in `REQ-SEQ-900007`.
   - **Startup versus resync rendezvous:** startup arms item 7 for its selected candidate, even when that candidate is in a later call. Resynchronization arms it only for the coincident-step case in spec S-SEQ-1003. Neither path emits or consumes a step while selecting the candidate. A host loop wrap uses resynchronization, not transport initialization; returning to step 0 is a result of the retained grid position, not a forced loop-wrap reset.
   - **Bypass and pre-roll:** the bypassed startup path initializes phase without a lane trigger. Bypass exit selects from its current playhead through resynchronization. Both entry paths apply the pre-roll bound from spec S-SEQ-1002; held-note tracking remains in M17. Pending live grid changes and input restarts keep their separate commit paths (items 1 and 8).
   - **Implementation latitude:** the selection helper's name and private result representation are local choices. No new public interface, host time-signature input, persisted phase field, input timestamp adjustment or compensation delay is introduced.

7. **Input rendezvous state (D-SEQ-62, D-SEQ-70; spec S-SEQ-1003)**:
   - **Code mapping:** `LaneEngine::InputRendezvous` privately owns the lifecycle and original musical beat. A single state distinguishes inactive, armed, deferred and deferred-to-next-block, avoiding contradictory flags; its transitions centralize arming, deferral, cross-call resumption and clearing. `LaneEngine` retains candidate identity, clock mapping, source selection, gate scheduling and MIDI generation. No public interface or module boundary changes.
   - The pending check belongs to the candidate selected in item 6, not implicitly to step 0 or the first callback. Carry its step/loop identity and original musical beat through deferral. At the candidate, run commits and the source check before the trigger path; waiting does not advance the step cursor.
   - Schedule the follow-up relative to the candidate's mapped sample, not the callback start. Inside the call this can use `clock.toBeat(onsetOffset + 1)`; at the exclusive end, retain a next-sample marker for the next non-empty call. Materialize that marker using the new `BlockClock` before M17 queries lane timeline candidates (during its existing settings/context stage). Same-offset non-final pieces (D-SEQ-51) suppress its execution; zero-sample calls (D-SEQ-53) do not advance it. This preserves the sample-based wait across a tempo or chunk boundary without stretching it through an old-tempo beat deadline.
   - M17's input-before-lane ordering applies to the follow-up. The trigger receives an explicit onset offset separately from the original musical beat; gate scheduling uses the original beat and clamps the end against the actual deferred onset. Following steps are still derived from the unchanged grid tuple.
   - Phase initialization, stop, reset and resynchronization invalidate the previous candidate's rendezvous. Resynchronization then arms only its newly selected coincident candidate. The fixed-size private state remains audio-thread-owned; no allocation or cross-thread handoff is needed.

8. **Restart (S-SEQ-409, D-SEQ-68)**. Trigger detection runs in `onHeldNotesChanged` after item 3, only while `running_` and the beat is not pre-roll, and only for `restartMode != never`; `lastObservedPitches_` and `lastObservedSource_` are always updated. `previous`/`current` are the selected source before/after the event:
   - Trigger rules are defined by REQ-SEQ-40002..REQ-SEQ-40004 and REQ-SEQ-40012 (S-SEQ-409) and not repeated here. Implementation notes: `chordChange` compares `lastObservedPitches_` with the new pitch set; a change to an empty source is a release (S-SEQ-902), not a trigger, so every mode requires `current` non-empty; a Note-On of an already held pitch leaves the pitch set unchanged (D-SEQ-49); `firstNote` and `laneNoteChange` compare `previous`/`current` of the live source, never `latchMemory_`.
   - On trigger, if `restartBoundaryBeat_` is already set → ignore (REQ-SEQ-40008). Else `restartBoundaryBeat_ = boundary(T0)` with `T0 = clock.beatAt(offset)`: `immediate` → `T0` (fires on the same sample, after the held-note update); `nextStep` → `nextStepStart_.effectiveBeat` (swung). The boundary depends only on the lane's own timeline, never on the transport state (REQ-SEQ-40011).
   - **Execution** (`processNextTimelineEvent` when the boundary is the earlier or equal event): clear `restartBoundaryBeat_`; use the consumed step's identity and onset to suppress a duplicate under REQ-SEQ-40007, not a blanket guard on all startup waiting time. Otherwise at `T = boundary`: `releaseOwner(owner_, clock.toSampleOffset(T))` (REQ-SEQ-40006; latch memory untouched, REQ-SEQ-40010); `k := 0`, `phaseOffset = reanchorPhaseOffset(T, 0, committedLayout_)`; then run **step start** (item 1) for step 0 at `T` including pending commits and scheduling the next step. When the boundary equals the next step start, the restart replaces that step start (no double trigger). Step 0 is not swung again (like item 1.1). The note is read from `heldNotes` at `T` (REQ-SEQ-40009). Muted lanes restart silently; the position keeps running (S-SEQ-405).
   - **Ordering** (verified against `SequencerCore::process` step 5): at equal sample offsets the held-note update runs before a lane event (D-SEQ-14.4), and `onHeldNotesChanged` is only called while `transportPlaying_`. An `immediate` restart therefore reads the updated chord. Non-final pieces of an oversized same-offset group (D-SEQ-51) suppress lane events, so the restart fires after the final piece and sees the full group.
   - **Startup interaction:** a pending future startup candidate is not an interval in which input restarts are disabled. Evaluate source changes under spec S-SEQ-409; an executing restart invalidates the replaced startup candidate and its rendezvous. A coincident restart uses the single step-start path rather than emitting both the project-selected step and a restart step.
   - **Clearing**: `stop`, `resynchronize`, transport initialization and `reset` clear the pending restart; `updateSettings` clears it when `restartMode` becomes `never`. Resynchronization itself does not change phase (item 6). While stopped no trigger is evaluated, so no restart is pending.
   - Real-time safety: no allocation; `std::bitset<128>` is fixed size. The pitch set is read through a new `[RT]` helper `selectSourcePitches(heldNotes, selector) -> std::bitset<128>` next to `selectSource` (M08).

Note-Off guarantee (S-SEQ-903): lane voices always carry a finite scheduled end in the registry; grid/step-count/timing-source changes never drop them (they end at their scheduled beat); stop/mute/latch-end/discontinuity/bypass release them explicitly.

### S-SEQ-1000404: M15 Transport tracker — `TransportTracker.h/.cpp` (#11)

M15 classifies transport transitions and builds the host-relative `BlockClock`; M14 owns phase initialization and candidate selection (D-SEQ-70). `started` identifies a transport lifecycle edge, not the musical start of a lane step. D-SEQ-16's continuity tolerance remains confined to transition/window tracking rather than shifting a lane's origin.

Illustrative sketch (transport interfaces; declarations are owned by `TransportTracker.h`):

```cpp
namespace phu::arpeggiator {
struct TransportInfo {                    // filled by the adapter from the host playhead (M19)
    bool isPlaying = false;
    bool hasMusicalPosition = false;      // host delivered PPQ position
    Beats playheadBeat = 0;               // PPQ at sample 0 of the block
    double tempoBeatsPerMinute = 0;       // <= 0 or missing -> treated as not playing (D-SEQ-20)
    bool isLooping = false;               // host loop (cycle) active; with loopStartBeat/loopEndBeat used only by
    Beats loopStartBeat = 0;              // the adapter to cut a host block at the loop wrap (D-SEQ-59); the core ignores them
    Beats loopEndBeat = 0;
};
enum class TransportTransition : std::uint8_t {
    idle,           // not playing, was not playing
    started,        // playing now, was not (or first playing block after reset, D-SEQ-20)
    stopped,        // was playing, now not (incl. position/tempo became unavailable, D-SEQ-20)
    continuous,     // playing, playhead continues (within tolerance, D-SEQ-16)
    discontinuity   // playing, backward move or forward jump > one buffer (S-SEQ-10)
};
struct TransportUpdate { TransportTransition transition; BlockClock clock; };

class TransportTracker {
public:
    void reset() noexcept;    // forget history -> next playing block reports `started`
    // isPlaying := info.isPlaying && info.hasMusicalPosition && tempo > 0 && sampleRate > 0 (D-SEQ-20).
    // clock: blockStart = playhead; windowEnd = playhead + numSamples/spb.
    // continuous: windowStart = expectedNextBeat (previous windowEnd); else windowStart = blockStart.
    // Discontinuity if blockStart < expected - tol  or  blockStart > expected + (windowEnd - blockStart) + tol,
    // tol = playheadJitterToleranceSamples / samplesPerBeat.
    // advanceExpectation = false (same-offset piece, D-SEQ-51): the expectation is set to clock.windowStartBeat instead
    // of windowEndBeat, so the next call with the same playhead is `continuous` with the same window start.
    [[nodiscard]] TransportUpdate update(const TransportInfo&, double sampleRate, int numSamples,
                                         bool advanceExpectation = true) noexcept; // [RT]
private:
    bool wasPlaying_ = false;
    bool hasHistory_ = false;
    Beats expectedNextBeat_ = 0;
};
}
```

### S-SEQ-1000405: M16 Pass-through filter — `PassThroughFilter.h/.cpp` (#11)

```cpp
namespace phu::arpeggiator {
struct PassThroughPolicy {
    bool thru = false;
    bool consume = true;
    std::bitset<constants::midi::channelCount> followedChannels;     // bit (channel-1)
    // S-SEQ-303: thru && !(consume && followed(channel))
    [[nodiscard]] bool passesNoteOn(int channel) const noexcept;
};
// followed = chordInputChannel ∪ { followChannel of every lane whose CURRENT inputMode == channel } (D-SEQ-25)
[[nodiscard]] PassThroughPolicy makePassThroughPolicy(const GlobalParameters&,
                                                      std::span<const LaneParameters, constants::lanes::laneCount>) noexcept;

class PassThroughFilter {
public:
    void reset() noexcept;
    // `event` already normalized (normalizeNoteEvent). Note-On: if policy passes -> voices.startVoice(
    // {passThroughOwner, ch, pitch, vel, noScheduledEnd}) and remember the handle per input key (ch,pitch),
    // replacing any previous entry (whose voice the registry retriggered). Note-Off: passed iff a handle is
    // remembered for the key (S-SEQ-303, independent of current Thru/Consume) -> voices.endVoice(handle) (may be
    // suppressed after ownership transfer, S-SEQ-901); entry cleared. CC64: nothing (interpreted by HeldNoteTracker
    // only; the raw CC64 is copied to the output by the adapter, D-SEQ-31). The filter never outputs non-note events.
    void process(const MidiEvent& event, const PassThroughPolicy&, VoiceRegistry&, OutputEventBuffer&) noexcept; // [RT]
    // Bypass enter (S-SEQ-21), transport stop and discontinuity (S-SEQ-10, D-SEQ-17): forget remembered handles (the caller
    // releases the voices via releaseAll). A later input Note-Off for such a key finds no handle and is suppressed.
    void clearTracking() noexcept;
    // During bypass (D-SEQ-27): remember raw note state per key (Note-On sets, release clears).
    void trackRawNote(const MidiEvent& normalizedEvent) noexcept;
    // Bypass exit (D-SEQ-27): adopt each raw-held key as a pass-through voice (no output) and remember its handle.
    void adoptRawNotes(VoiceRegistry&) noexcept;
private:
    std::array<std::array<VoiceHandle, constants::midi::pitchCount>, constants::midi::channelCount> passedVoiceByKey_{};
    std::array<std::bitset<constants::midi::pitchCount>, constants::midi::channelCount> rawHeld_{};
    std::array<std::array<std::uint8_t, constants::midi::pitchCount>, constants::midi::channelCount> rawVelocity_{};
};
inline constexpr OwnerId passThroughOwner = static_cast<OwnerId>(constants::lanes::laneCount);
}
```

### S-SEQ-1000406: M17 Block types, configuration, sequencer core — `BlockTypes.h`, `SequencerConfiguration.h/.cpp`, `SequencerCore.h/.cpp` (#11)

```cpp
// BlockTypes.h
namespace phu::arpeggiator {
// TransportInfo: see M15 (TransportTracker.h)
struct BlockInput {                       // one core call = one chunk of a host block (D-SEQ-51)
    // Note events and CC64 only (D-SEQ-31), sorted by sampleOffset (stable), offsets relative to the chunk start and
    // in [0, numSamples-1]; size <= inputEventsPerChunk.
    std::span<const MidiEvent> events;
    TransportInfo transport;              // playheadBeat = playhead at the chunk start
    double sampleRate = 0;                // Hz, > 0
    int numSamples = 0;                   // >= 0; 0 = no-op call (D-SEQ-53), the adapter never sends it
    bool bypassed = false;                // host bypass (S-SEQ-21)
    // D-SEQ-51: all events are at offset 0 and are a non-final piece of one oversized same-offset group; the core
    // processes block-start actions, voice ends at sample 0 and these events only (no lane step starts, no
    // later items) and does not advance its window; the next call repeats the same chunk start.
    bool moreInputAtSameOffset = false;
};
struct LaneDiscardState {                 // D-SEQ-32 revisioned discard report, per lane
    std::uint32_t discardRevision = 0;    // LaneEngine::discardRevision()
    std::array<std::uint64_t, constants::lanes::maximumStepCount> discardedAtRevision{}; // 0 = not discarded
};
using StepDiscardState = std::array<LaneDiscardState, constants::lanes::laneCount>;   // audio -> message
struct BlockResult {                      // side information besides the events
    bool discardStateChanged = false;     // a lane recorded a discard or cleared its mask in this call
    std::uint32_t droppedOutputEvents = 0;            // this call (D-SEQ-30)
};
// Output = OutputEventBuffer (M06), filled by processBlock.
}

// SequencerConfiguration.h
namespace phu::arpeggiator {
// GlobalParameters: see M12 (LaneConfiguration.h)
struct SequencerConfiguration {           // all host parameters, validated; built per block (M20)
    GlobalParameters global;
    std::array<LaneParameters, constants::lanes::laneCount> lanes;
    friend constexpr bool operator==(const SequencerConfiguration&, const SequencerConfiguration&) noexcept = default;
};
struct PatternSnapshot {                  // non-parameter audio data; trivially copyable
    std::array<LanePattern, constants::lanes::laneCount> lanes{};
    std::uint64_t documentRevision = 0;   // PatternDocument::revision() when the snapshot was made (D-SEQ-32)
};
[[nodiscard]] SequencerConfiguration defaultSequencerConfiguration() noexcept;      // S-SEQ-20
[[nodiscard]] SequencerConfiguration clampConfiguration(const SequencerConfiguration&) noexcept; // [RT] S-SEQ-17
}

// SequencerCore.h — top-level composition
namespace phu::arpeggiator {
struct PlaybackStatus {                   // audio -> editor (M18 TripleBuffer); trivially copyable
    std::array<LaneStatus, constants::lanes::laneCount> lanes{};
    bool transportPlaying = false;
    bool bypassed = false;
    std::uint32_t droppedOutputEventsTotal = 0;
    std::uint32_t hostOutputGrowthCount = 0;      // set by the adapter (D-SEQ-54, A-43)
};

class SequencerCore {
public:
    SequencerCore() noexcept;                       // S-SEQ-20 state; all members fixed-size (no heap)
    // [prepare, audio stopped] Only marks a pending reset; emits nothing. The next processBlock first releases
    // all sounding voices at offset 0 (D-SEQ-44), then resets all state to S-SEQ-20/stopped (S-SEQ-1000502 step 0); the first
    // playing block afterwards is a transport start (D-SEQ-20).
    void reset() noexcept;
    // [RT] Adopt new pattern data (called by the adapter at the start of a host block, before the first chunk).
    // Ignores snapshots whose documentRevision is lower than the current one. Copies the snapshot verbatim into
    // the core-owned PatternSnapshot and calls LaneEngine::onPatternAdopted per lane (clears a lane's discard mask
    // once the document has acknowledged all its discards). It never writes step data: discarded slots are
    // masked at read time (D-SEQ-32, I-1).
    void setPatterns(const PatternSnapshot&) noexcept;
    // [RT] One core call per chunk (S-SEQ-1000502 of this doc, D-SEQ-51). `output` must have capacity >= outputEventsPerBlock;
    // it is cleared first. Returns side information.
    BlockResult processBlock(const BlockInput&, const SequencerConfiguration&, OutputEventBuffer& output) noexcept;
    [[nodiscard]] PlaybackStatus playbackStatus() const noexcept;   // [RT] after processBlock
    [[nodiscard]] StepDiscardState stepDiscardState() const noexcept; // [RT] D-SEQ-32

private:
    SequencerConfiguration configuration_ = defaultSequencerConfiguration();
    PatternSnapshot patterns_{};
    HeldNoteTracker heldNotes_;
    VoiceRegistry voices_;
    PassThroughFilter passThrough_;
    TransportTracker transport_;
    std::array<LaneEngine, constants::lanes::laneCount> lanes_;   // constructed with OwnerId 0..7
    bool wasBypassed_ = false;
    bool flushPending_ = false;                                    // D-SEQ-44
    bool transportPlaying_ = false;        // implementation addition (#11): last-seen transport
                                            // play state, so playbackStatus() can report it after
                                            // processBlock returns without re-deriving it from the
                                            // TransportTracker's internal (non-public) state.
    std::uint32_t droppedTotal_ = 0;
};
}
```

`SequencerCore` sets `voices_.setVoiceLimit(lane, maximumVoicesPerLane)` for each lane and unlimited for `passThroughOwner` (S-SEQ-904 limits lanes only). Size: ≈ 140 KB, held by value inside the processor (no heap per block). The adapter's chunking (M19, D-SEQ-51) guarantees `events.size() <= inputEventsPerChunk` and `numSamples <= samplesPerChunk`.

### S-SEQ-1000407: M20 (core part) Parameter snapshot → configuration — `ParameterSnapshot.h`, `ConfigurationBuilder.h/.cpp` (#13)

The JUCE-free half of the parameter path, so it is unit-testable without JUCE (S-SEQ-18).

```cpp
namespace phu::arpeggiator {
// Raw values exactly as read from the host parameters (one atomic load each), before validation.
// Bools as 0/1 floats are converted by the reader; choices are 0-based indices; ints are rounded integers.
struct RawLaneParameterValues;  // one int per LaneParameters member, named like the parameter suffix; see ParameterSnapshot.h
struct ParameterSnapshot {
    int thru, consume, chordInputChannel;
    std::array<RawLaneParameterValues, constants::lanes::laneCount> lanes;
};
// Clamps every field to its constants range, maps indices to enums via the registries (S-SEQ-17 validation).
[[nodiscard]] SequencerConfiguration buildConfiguration(const ParameterSnapshot&) noexcept;   // [RT]
}
```

### S-SEQ-1000408: M21 (core part) Pattern document — `PatternDocument.h/.cpp` (#14)

Message-thread model of all non-parameter state (S-SEQ-12, S-SEQ-13): step data, text-grid text, applied grid, lane color, lane name (`LaneDocument::name`, `std::string`, empty = default, ≤ `lanes::maximumNameLength` = 24, S-SEQ-408, D-SEQ-65) and the lane display order. The display order is `LaneOrder` (`lib/arpeggiator/LaneOrder.h/.cpp`, pure value type): `std::array<int, laneCount>` holding lane indices by display position; `identity()`, `isValid()` (permutation of 0..7), `positionOf(lane)`, `laneAt(position)`, `moved(from, to)` (remove + insert, others shift) and `sanitized()` (invalid → identity). `PatternDocument` owns one `LaneOrder` (global, not per lane, not in `LaneState`). Pure C++ so state logic is testable without JUCE.

```cpp
namespace phu::arpeggiator {
struct LaneColor { std::uint8_t red, green, blue;               // opaque RGB (S-SEQ-12)
                   friend constexpr bool operator==(const LaneColor&, const LaneColor&) noexcept = default; };
[[nodiscard]] constexpr LaneColor defaultLaneColor(int laneIndex) noexcept;   // constants::colors::defaultLanePalette

struct LaneDocument {
    LanePattern pattern;                 // steps + applied (last valid) grid
    std::string textGridText;            // exactly what the user typed (may be invalid, S-SEQ-503)
    LaneColor color;
};

class PatternDocument {                  // [MT] only; PatternStore (M21) serializes access
public:
    PatternDocument();                                           // S-SEQ-20 defaults, palette colors
    void resetToDefaults();
    [[nodiscard]] const LaneDocument& lane(int laneIndex) const; // index clamped
    void setStepEnabled(int laneIndex, int stepIndex, bool enabled);
    void setStepValue(int laneIndex, int stepIndex, VelocityMode, int value);  // clamped
    // Parses; text is always stored. If valid: appliedTextGrid = grid. Returns the parse result for display (S-SEQ-503).
    TextGridParseResult setTextGridText(int laneIndex, std::string text);
    void setLaneColor(int laneIndex, LaneColor);
    // D-SEQ-32: applies the core's discard report. For each lane with state.discardRevision > acknowledged revision:
    // every slot s with discardedAtRevision[s] != 0 and stepEditRevision[s] <= discardedAtRevision[s] is reset to
    // defaultStepData() (edits made after the snapshot the core had seen survive); then
    // acknowledgedDiscardRevision = state.discardRevision. Idempotent; bumps revision() if anything changed.
    void applyDiscardState(const StepDiscardState&);
    // Used by state loading (M22): replace a lane's data wholesale; the applied grid is re-derived by parsing
    // the stored applied text (D-SEQ-9). Keeps acknowledgedDiscardRevision of the lane (core counters are not reset).
    void setLane(int laneIndex, LaneDocument);
    // Monotonic; every mutator increments it and stamps stepEditRevision of each step slot it writes.
    [[nodiscard]] std::uint64_t revision() const noexcept;
    [[nodiscard]] PatternSnapshot makeSnapshot() const;          // 8 LanePatterns + documentRevision = revision()
private:
    std::array<LaneDocument, constants::lanes::laneCount> lanes_;
    std::uint64_t revision_ = 1;
};
}
```

### S-SEQ-1000409: M23 (core part) Display scale — `DisplayScale.h/.cpp` (#15)

Pure geometry for S-SEQ-14 (common time scale), testable without JUCE.

```cpp
namespace phu::arpeggiator {
struct LaneDisplayGeometry {
    double loopWidthPixels = 0;                                         // loopLengthBeats * pixelsPerBeat
    std::array<double, constants::lanes::maximumStepCount + 1> stepStartPixels{}; // [stepCount] = loop end
    int stepCount = 0;                                                  // 0: empty grid -> "no grid" placeholder
};
struct DisplayScale {
    double pixelsPerBeat = 0;
    double contentWidthPixels = 0;     // longest loop * pixelsPerBeat; > available -> horizontal scrolling
    std::array<LaneDisplayGeometry, constants::lanes::laneCount> lanes{};
};
// pixelsPerBeat = availableWidth / longestLoopBeats, then raised to minimumStepDisplayWidth / shortestStepBeats
// if any step would be narrower than constants::editor::minimumStepDisplayWidth (S-SEQ-14). Swing ignored (S-SEQ-14).
// All lanes empty -> pixelsPerBeat 0, all widths 0.
[[nodiscard]] DisplayScale computeDisplayScale(std::span<const GridLayout, constants::lanes::laneCount> layouts,
                                               double availableWidthPixels) noexcept;
}
```

The editor computes layouts from the *requested* configuration (parameters + document), i.e. it shows the active timing source immediately; the playback indicator (`LaneStatus::currentStepIndex`) refers to the committed grid and is drawn only if `currentStepIndex < stepCount` of the displayed layout (while a grid change is pending the indicator refers to the committed grid; it is hidden if out of range).

---

### S-SEQ-1000410: M26 Lane state — `LaneState.h/.cpp` (implemented, #41)

Canonical per-lane value (S-SEQ-22): everything of one lane except host-parameter authority. Pure C++ (S-SEQ-2202); `ValueTree` conversion is adapter code (S-SEQ-1000607).

```cpp
namespace phu::arpeggiator {
struct LaneState {                 // composes existing types; no new fields beyond S-SEQ-2201
    LaneParameters configuration;      // M12: all lane parameters incl. mute, latch (S-SEQ-12 parameters)
    LaneDocument      document;        // S-SEQ-408: LanePattern (steps, velocities), textGridText, applied grid, color
    friend bool operator==(const LaneState&, const LaneState&) = default;   // copy = deep value copy (S-SEQ-2203); LaneDocument == ignores revision counters
};
[[nodiscard]] LaneState defaultLaneState(int laneIndex);   // S-SEQ-20 defaults
}
```

Relationship: `LaneState` is the snapshot of one lane across the host-parameter side (`ParameterSnapshot`, M20) and the pattern side (`PatternDocument`, M21). Applying a `LaneState` writes parameters through APVTS with host notification and the document via `PatternStore` (D-SEQ-55); the audio thread keeps receiving data only via the existing paths (S-SEQ-7). Version/migration rules are those of M22 (S-SEQ-2205 = S-SEQ-13).

### S-SEQ-1000411: M27 Lane commands — `LaneCommand.h/.cpp`, `LaneCommands.h/.cpp`, `LaneCommandRegistry.h/.cpp` (implemented, #42/#43)

```cpp
namespace phu::arpeggiator {
class LaneCommand : public sequencing::Command {         // S-SEQ-2303
public:
    LaneCommand(LaneStateAccess& access, int laneIndex);   // #42: access instead of a state copy; memento is captured in execute()
    void execute() final;      // savedState = current lane (via LaneStateAccess); doExecute(); write back
    void undo() final;         // write savedState back
protected:
    virtual void doExecute(LaneState&) = 0;
    int laneIndex() const;     // savedState_ and access are private
};
class LaneStateAccess {        // interface implemented by the adapter (PatternStore + APVTS); lets commands stay JUCE-free
public: virtual ~LaneStateAccess() = default;
    virtual LaneState get(int lane) const = 0; virtual void set(int lane, const LaneState&) = 0;
};
}
```

Concrete commands (S-SEQ-2402): Reverse/Rotate/Invert steps (Rotate in text-grid mode also rotates the valid grid text and `appliedTextGrid` with the steps; no-op for an invalid or single-entry grid, REQ-SEQ-240019/REQ-SEQ-240020); FillRandom (seed + probability, deterministic via a local PRNG, not `std::rand`), ArithmeticSequence (writes the value and switches the step on, clamped by `setValue` to the mode range; no-op in Incoming mode), Euclidean (Bjorklund, rotation positive = right; S-SEQ-240202, REQ-SEQ-240010/REQ-SEQ-240011); SetStepOn/SetStepVelocity/ClearLane/FillLane; Set{InputMode, FollowIndex, FollowChannel, OutputChannel, Transpose, Gate, VelocityMode, StepCount, TimingSource, BaseTiming, TextGrid, Mute, Latch, LaneColor}. Inputs are clamped/validated with the M01 limits; step operations act on the lane's active step count. Commands are constructed as `(LaneStateAccess&, int lane, args...)`; configuration commands clamp via `clampLaneParameters` and keep I-1 (`applyStepCountChange`); `SetBaseTiming(index, subdivision, swing)`; `FillRandom` seed is `uint32_t` (splitmix64). `LaneCommandRegistry` (S-SEQ-2408) maps name (without the `Command` suffix) → `Factory(LaneStateAccess&, int lane, const CommandArguments{numbers, text}&)`; `createCommand(name, access, lane, args)` returns `nullptr` for unknown names; owned by the adapter and passed by reference (no global singleton, D-SEQ-56). `SetLaneNameCommand(access, lane, text)` (S-SEQ-240204; truncates to 24, D-SEQ-65) is a normal `LaneCommand` registered as `SetLaneName`. `MoveLaneCommand(LaneOrderAccess&, from, to)` (S-SEQ-240206, D-SEQ-65) derives from `sequencing::Command` (not `LaneCommand`, no `LaneState` involved) and stores the previous `LaneOrder` as memento; `LaneOrderAccess` (`get()`/`set(const LaneOrder&)`) is the adapter interface; out-of-range or same-position moves are no-ops that are not pushed to the history. `PasteLaneCommand(access, lane, const LaneState& clipboard)` (S-SEQ-240205, D-SEQ-64; the name is part of the pasted `LaneState`): `doExecute` assigns the clipboard `LaneState`, then restores the target's colour, then re-applies `clampLaneParameters`/`applyStepCountChange` (I-1). Not registered in `LaneCommandRegistry`: it needs a `LaneState` argument and the generic `CommandArguments` stay numbers/text; the adapter constructs it directly (`LaneEditHistory::pasteLane`). `RandomGridCommand(access, lane, const RandomGridParameters&)` (S-SEQ-240202, REQ-SEQ-240016/REQ-SEQ-240017, D-SEQ-66): `doExecute` calls `generateRandomGrid` (M05); on `nullopt` it leaves the lane unchanged; otherwise it applies the grid through the helper shared with `SetTextGridCommand` (`textGridText = formatTextGrid(grid)`, `appliedTextGrid = grid`, `configuration.timingSource = TimingSource::textGrid`, then `finalize`), so the step data transfer and I-1 are those of S-SEQ-502 and one `execute()` is one undo step. Registered as `RandomGrid` with `CommandArguments.numbers = {targetTicks, entryCount, allowedMask, seed}` (`allowedMask` is the `std::bitset` as an `int`, 21 bits). "Not recorded" for unsolvable input is enforced by the adapter (it calls `checkRandomGrid` before constructing the command and disables Apply), the same split as the no-op moves of `MoveLaneCommand` (D-SEQ-65). Depends on: M25, M26, M05 (text grid), M01.
