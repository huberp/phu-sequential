# phu-sequential — Architecture — 06-juce-adapter.md

## S-SEQ-1000006: JUCE adapter (`src/`, namespace `phu::plugin`)

### S-SEQ-1000601: M19 Processor, MIDI conversion, host transport — (#12)

> `processInternal` runs one block via `processPluginBlock` (S-SEQ-1000608), shared with the host-trace replay.

**Transport-entry boundary (D-SEQ-70):** M19 supplies host PPQ and MIDI offsets without startup snapping or latency compensation. `BlockEngine` continues rebasing PPQ only to chunk starts and host loop wraps (D-SEQ-51/D-SEQ-59). M14 selects the project-relative lane candidate through M17; this needs no additional host transport field or state-format change (spec S-SEQ-1001). Trace recording retains the host values so replay tests exercise the same scheduling boundary.

> **Implementation note (#12):** the audio-thread block logic (steps 0, 2-5) lives in `BlockEngine` (`src/BlockEngine.h/.cpp`, owns `core_`, `coreOutput_`, `inputChunk_`, `outputScratch_`, `outputOpen_`, `deferredInput_`) and `PluginProcessor` delegates to it with a temporary default configuration (S-SEQ-20) until M21 exists (M20 is implemented: `PluginProcessor` builds the configuration per block from `ParameterReader` via `buildConfiguration`, and `getBypassParameter()` returns the `bypass` parameter). Step 1 (state/params), TripleBuffers and playback status are not yet implemented. JUCE exposes no public `MidiBuffer::data.getNumAllocated()`, so `OutputMidiWriter` tracks the byte budget logically against `outputMidiReserveBytes`.

```cpp
// HostTransport.h
namespace phu::plugin {
// [RT] Reads juce::AudioPlayHead::getPosition(): isPlaying = getIsPlaying(); playheadBeat = *getPpqPosition()
// (hasMusicalPosition = optional set); tempo = *getBpm() (0 if unset); isLooping/loopStartBeat/loopEndBeat =
// getIsLooping() && getLoopPoints() (ppqStart/ppqEnd, D-SEQ-59). Null playhead / nullopt -> not playing.
[[nodiscard]] arpeggiator::TransportInfo readHostTransport(juce::AudioPlayHead*) noexcept;
}

// MidiConversion.h — pure functions over preallocated storage, unit-tested in SequentialAdapterTests
namespace phu::plugin {
// Classification of one host message (D-SEQ-31): note events (Note-On incl. v=0, Note-Off) and CC64 go to the core
// (CC64 additionally raw to the output); everything else (other CCs, pitch bend, aftertouch, program change,
// SysEx, realtime, …) is raw-only: copied byte-for-byte from the host input to the output at its original offset.
enum class HostEventRoute : std::uint8_t { coreOnly, coreAndRaw, rawOnly };
[[nodiscard]] HostEventRoute routeOf(const juce::MidiMessageMetadata&) noexcept;                  // [RT]

// Streams the host buffer in input order into fixed-size chunks (D-SEQ-51). Holds a juce::MidiBuffer iterator, no storage
// of its own beyond the caller's fixed array; no per-host-block event ceiling.
class ChunkedInputReader {
public:
    ChunkedInputReader(const DeferredInputStore& deferred, const juce::MidiBuffer& hostInput, int numSamples,
                       int forcedCutSample = -1) noexcept; // [RT] deferred first, at offset 0; forcedCutSample in (0, n): chunk boundary (D-SEQ-59)
    // Fills `chunk` (capacity inputEventsPerChunk) with the next chunk's core events (offsets relative to the chunk
    // start) and returns its descriptor; false when the host block is exhausted. Rules: D-SEQ-51 / S-SEQ-1000601 step 3.
    struct ChunkDescriptor { int startSample; int numSamples; int eventCount; bool moreInputAtSameOffset; };
    bool next(std::span<sequencing::MidiEvent, sequencing::constants::capacity::inputEventsPerChunk> chunk,
              ChunkDescriptor&) noexcept;                                                     // [RT]
};

// Fixed-capacity output writer over the processor-owned scratch juce::MidiBuffer `outputScratch_` (D-SEQ-45). Never
// allocates and never clears its target implicitly (the processor calls `beginBlock()` once per non-empty host block).
// Every append first checks the byte budget against `C = target.data.getNumAllocated()` (≥ outputMidiReserveBytes);
// eventBytes = message bytes + sizeof(int32) + sizeof(uint16) (9 for a 3-byte message). `free` = C − used bytes;
// `open` = number of (channel, pitch) whose Note-On was written and whose Note-Off was not yet written (bitset
// `outputOpen_`, 2048 bits, persists across host blocks; reset by prepareToPlay together with the core flush).
// Admission rules (D-SEQ-30, D-SEQ-45), all writes keep the invariant  free ≥ open · 9:
//   core Note-Off for an open key      : always written (invariant ⇒ room); open −= 1. Never refused.
//   core Note-Off for a non-open key   : suppressed (its Note-On was refused earlier, nothing sounds); not a loss.
//   core Note-On                       : written iff free − 9 ≥ noteOffReserveBytes (18 432); open += 1. Since
//                                        open ≤ 2048 = maximumSoundingVoices, the invariant holds after it.
//   raw release class (CC64 < 64,
//     CC120, CC123)                    : written iff free − 9 ≥ open · 9.
//   raw other (all other non-note msgs,
//     SysEx incl.)                     : written iff free − eventBytes ≥ noteOffReserveBytes + rawReleaseReserveBytes.
// Refused events are counted per class (droppedOutputEventsTotal) and jassert in debug builds.
class OutputMidiWriter {
public:
    OutputMidiWriter(juce::MidiBuffer& scratch, std::bitset<sequencing::constants::capacity::maximumSoundingVoices>& outputOpen) noexcept; // [RT]
    void beginBlock() noexcept;                                                                  // [RT] scratch.clear() (keeps storage)
    bool appendRaw(const juce::MidiMessageMetadata&, int sampleOffset) noexcept;                 // [RT]
    void appendCoreEvents(std::span<const sequencing::MidiEvent>, int offsetShift) noexcept;     // [RT]
    [[nodiscard]] std::uint32_t droppedEventCount() const noexcept;
};

// Zero-sample deferral store (D-SEQ-53). Fixed capacity, never allocates, cumulative across consecutive zero-sample host
// blocks; emptied only by `drainInto` at the next non-empty host block. Entries keep input order. Release-class events
// (Note-Off, Note-On v=0, CC64 < 64, CC120, CC123) store their 3 bytes inline (no arena use); other events use the
// arena. Insert rules:
//   release event r with identity id (Note-Off: channel+pitch; CC64/CC120/CC123: channel+controller): any earlier
//     deferred release event with the same id is removed (subsumed: all deferred events are delivered at offset 0 of
//     one block, where the final state of id is "released" either way), then r is appended. Hence at most
//     2096 = 2048 + 3·16 release entries exist. If the store is full, the oldest non-release entry is evicted (one
//     always exists because 2096 < deferredEventCapacity = 8192) and counted. Release events are never dropped.
//   non-release event: appended iff an entry and its arena bytes are free; otherwise the new event is refused and
//     counted (earliest events are kept). Removed/evicted entries are tombstones; compaction is in place (O(entries)).
class DeferredInputStore {
public:
    void insert(const juce::MidiMessageMetadata&) noexcept;                                      // [RT]
    [[nodiscard]] bool empty() const noexcept;
    template <typename Visitor> void forEach(Visitor&&) const noexcept;                         // [RT] input order, offset 0
    void clear() noexcept;                                                                       // [RT]
    [[nodiscard]] std::uint32_t droppedEventCount() const noexcept;                              // evicted + refused
private:
    struct Entry { std::uint32_t arenaOffset; std::uint16_t size; std::uint8_t inlineBytes[3]; std::uint8_t flags; };
    std::array<Entry, sequencing::constants::capacity::deferredEventCapacity> entries_{};
    std::array<std::uint8_t, sequencing::constants::capacity::deferredArenaBytes> arena_{};
};
}

// PluginProcessor.h
namespace phu::plugin {
class SequentialAudioProcessor final : public juce::AudioProcessor, private juce::Timer {
public:
    SequentialAudioProcessor();               // BusesProperties() with no buses; MIDI in/out via JucePlugin_* flags
    void prepareToPlay(double sampleRate, int maximumBlockSize) override;  // core.reset() (D-SEQ-44); outputOpen_.reset();
                                                                           // outputScratch_.ensureSize(outputMidiReserveBytes) (D-SEQ-45)
    void releaseResources() override {}
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;           // [RT] bypassed = bypass param
    void processBlockBypassed(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;   // [RT] same path, bypassed = true
    juce::AudioProcessorParameter* getBypassParameter() const override;                // "bypass" (D-SEQ-28)
    bool isMidiEffect() const override { return true; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return true; }
    double getTailLengthSeconds() const override { return 0.0; }
    int getNumPrograms() override { return 1; }                                        // D-SEQ-35
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}
    void getStateInformation(juce::MemoryBlock&) override;          // [MT or host thread] M22, D-SEQ-52
    void setStateInformation(const void*, int) override;            // [MT or host thread] M22, D-SEQ-52
    bool hasEditor() const override { return true; }
    juce::AudioProcessorEditor* createEditor() override;            // editor::PluginEditor

    juce::AudioProcessorValueTreeState& parameters() noexcept;      // M20
    PatternStore& patternStore() noexcept;                          // M21
    PresetManager& presetManager() noexcept;                        // M22
    [[nodiscard]] bool pollPlaybackStatus(arpeggiator::PlaybackStatus&) noexcept; // [MT] single consumer (editor timer)

private:
    void timerCallback() override;      // 30 Hz [MT]: drain step-discard mailbox into PatternStore (D-SEQ-32)
    void processInternal(juce::MidiBuffer&, int numSamples, bool bypassed) noexcept; // [RT]

    juce::AudioProcessorValueTreeState parameters_;          // M20 layout incl. bypass
    ParameterReader parameterReader_;                        // cached std::atomic<float>* (M20)
    PatternStore patternStore_;                              // M21: owns PatternDocument + TripleBuffer<PatternSnapshot>
    PresetManager presetManager_;                            // M22
    LaneSoloState laneSoloState_;                             // atomic runtime solo mask; never serialized/automated
    arpeggiator::SequencerCore core_;                        // audio thread only (after construction)
    sequencing::OutputEventBuffer coreOutput_{sequencing::constants::capacity::outputEventsPerBlock};
    std::array<sequencing::MidiEvent, sequencing::constants::capacity::inputEventsPerChunk> inputChunk_{}; // reused
    juce::MidiBuffer outputScratch_;                         // D-SEQ-45: reserved in prepareToPlay, never swapped, never grown on audio
    std::bitset<sequencing::constants::capacity::maximumSoundingVoices> outputOpen_; // D-SEQ-45: written Note-On without Note-Off
    DeferredInputStore deferredInput_;                       // D-SEQ-53: cumulative events of zero-sample host blocks (in-object)
    std::uint32_t hostOutputGrowthCount_ = 0;                // D-SEQ-54: audio-thread growths of the host buffer (deviation, A-43)
    sequencing::TripleBuffer<arpeggiator::PlaybackStatus> playbackStatus_;
    sequencing::TripleBuffer<arpeggiator::StepDiscardState> stepDiscards_;  // D-SEQ-32: audio -> processor timer
    // D-SEQ-52: complete versioned state (parameters + patterns) from setStateInformation / preset load -> audio.
    struct PendingState { std::uint64_t generation; arpeggiator::SequencerConfiguration parameters;
                          arpeggiator::PatternSnapshot patterns; };
    sequencing::TripleBuffer<PendingState> pendingState_;
    std::mutex stateMutex_;                                  // [non-audio] serializes state producers (never audio)
    std::uint64_t stateGeneration_ = 0;                      // guarded by stateMutex_
    std::atomic<std::uint64_t> latestStateGeneration_{0};    // = stateGeneration_ after each publish (read by callAsync callbacks)
    std::atomic<std::uint64_t> parametersSyncedGeneration_{0}; // APVTS reflects generation g; advanced only by CAS-max (D-SEQ-52)
    std::uint64_t apvtsAppliedGeneration_ = 0;               // message thread only: last generation written into APVTS
    std::uint64_t audioStateGeneration_ = 0;                 // audio only: last applied PendingState generation
    arpeggiator::SequencerConfiguration stateParameters_{};  // audio only: used while APVTS lags (D-SEQ-52)
    std::uint32_t droppedOutputEventsTotal_ = 0;
};
}
```

`processInternal` (audio thread), per host block (`n = numSamples`):

0. If `n == 0` (D-SEQ-53): no core call and the writer/scratch is not touched (no target is cleared). Every event of `midi` is inserted, in input order, into `deferredInput_` (`DeferredInputStore` rules: cumulative across consecutive zero-sample blocks, release-class events never dropped, evictions/refusals of non-release events counted); then `midi.clear()` (keeps storage, no allocation). Nothing is emitted; all core state (pending Note-Offs, transitions, flushes) stays pending.
1. **State and parameters**: if `pendingState_.update()` and its `generation > audioStateGeneration_`: `audioStateGeneration_ = generation`, `stateParameters_ = parameters`, `core_.setPatterns(patterns)` (D-SEQ-52). `cfg = (parametersSyncedGeneration_.load(acquire) < audioStateGeneration_) ? stateParameters_ : buildConfiguration(parameterReader_.read(soloMask))` — the loaded parameters and patterns become active in the **same** block and stay active until APVTS has caught up. `soloMask` is one relaxed atomic snapshot from `LaneSoloState`; `ParameterReader` applies it as an effective-mute overlay without changing Mute parameters. Then, if `patternStore_.audioSide().update()` → `core_.setPatterns(read())` (older document revisions are ignored by the core).
2. `transport = readHostTransport(getPlayHead())`; `OutputMidiWriter writer(outputScratch_, outputOpen_)`; `writer.beginBlock()`. The host buffer `midi` is only **read** in steps 2–4. **Pass 1 (raw, D-SEQ-31)**: iterate `deferredInput_` (offset 0) then `midi`; every `rawOnly`/`coreAndRaw` event → `writer.appendRaw` at its original offset. Non-note events are never filtered by Thru/Consume/bypass and never enter a core queue.
3. **Pass 2 (chunks, D-SEQ-51)**: `ChunkedInputReader` over `deferredInput_` + `midi` (core-routed events only, offsets clamped to `[0, n−1]`). Chunk rules: a chunk `[a, b)` is cut only between complete sample-offset groups, so every event offset of the chunk lies in `[a, b)`; `b − a ≤ samplesPerChunk`; ≤ `inputEventsPerChunk` events; the last chunk ends at `n` (a chunk may have no events). If one offset group at `s` alone exceeds `inputEventsPerChunk`: the preceding chunk ends at `s`; the group is split, in input order, into pieces of ≤ `inputEventsPerChunk` events; every piece but the last is a core call starting at `s` with `moreInputAtSameOffset = true`; the last piece starts the regular chunk `[s, b)`. Nothing is dropped and there is no per-host-block event ceiling. **Loop wrap (D-SEQ-59)**: if the host is playing and looping, `w = loopWrapSampleOffset(ppq, loopStart, loopEnd, spb, n)`; if `w >= 0` a chunk always ends at `w` (host events at `w` belong to the chunk starting at `w`).
4. Per core call: `input.transport.playheadBeat += a / samplesPerBeat` (chunks at or after a loop wrap `w`: `playheadBeat = loopStart + (a − w) / samplesPerBeat`, so the core's TransportTracker reports the jump as a discontinuity exactly at `w`, D-SEQ-59), offsets relative to `a`; `result = core_.processBlock(input, cfg, coreOutput_)`; `writer.appendCoreEvents(coreOutput_.events(), a)` (drained after every call); if `result.discardStateChanged` → remember to publish.
5. **Copy to host (D-SEQ-45, D-SEQ-54)**: `needed = outputScratch_.data.size()`; `midi.clear()` (keeps storage). If `midi.data.getNumAllocated() < needed` → growth path: `midi.ensureSize(outputScratch_.data.getNumAllocated())`, `++hostOutputGrowthCount_` (the only audio-thread allocation of the plugin; known deviation from S-SEQ-17, A-43). Then `midi.addEvents(outputScratch_, 0, -1, 0)` — implemented as the byte-identical append `midi.data.addArray(outputScratch_.data)` (scratch is already sorted and well-formed; avoids `addEvent`'s per-event insertion search; within capacity it does not allocate). `deferredInput_.clear()`. `playbackStatus_.write(core_.playbackStatus())` (with `droppedOutputEventsTotal_ += writer.droppedEventCount() + deferredInput_.droppedEventCount()` and `hostOutputGrowthCount_`); if a discard changed: `stepDiscards_.write(core_.stepDiscardState())`.

Output buffer (D-SEQ-45, D-SEQ-54). No `swapWith`: the processor keeps exactly one output store, `outputScratch_`, reserved with `ensureSize(outputMidiReserveBytes)` in `prepareToPlay` (message thread) and never exchanged, so its capacity cannot erode. The host buffer is a host-owned `juce::MidiBuffer` whose storage is a `juce::Array<uint8>`; the processor cannot reach it before the first `processBlock`, and any growth of it allocates. The only zero-allocation guarantee available is therefore "the merged output fits in the host buffer's existing storage". Policy when it does not: grow the host buffer once, directly to the full scratch capacity, on the audio thread, and count it. Rationale: truncating instead could drop Note-Offs (stuck notes, violating S-SEQ-903), which is worse than one allocation; JUCE plugin wrappers reuse one `MidiBuffer` object per instance and `clear()` keeps its storage, so in practice the growth happens at most once per host buffer object (typically in the first dense block) and never again; a host that hands a fresh small buffer every block would grow every such block — visible in `PlaybackStatus::hostOutputGrowthCount`. Tagged as a known deviation from S-SEQ-17, raised for the owner as A-43; the RT test asserts 0 allocations once the host buffer has the reserved capacity and exactly 1 for a first dense block into a small buffer.

What can and cannot be dropped (C = 1 048 576 scratch bytes, 9 bytes per 3-byte event; `OutputMidiWriter` rules):
- Core input (note/CC64): never dropped (D-SEQ-51 chunking, no per-host-block ceiling).
- Core output buffer: never refuses anything (S-SEQ-502 bound 13 376 ≤ 14 336 general slots; Note-Offs own 2048 reserved slots, M06).
- Generated Note-Offs (lane and pass-through, incl. stop/bypass/flush releases) in the host output: never dropped. Invariant `free ≥ open·9`, `open ≤ 2048`, worst case 2048·9 = 18 432 bytes (`noteOffReserveBytes`) that raw events and Note-Ons can never consume.
- Raw release-class input (CC64 < 64, CC120, CC123): written while `free − 9 ≥ open·9`, i.e. at least (C − 18 432)/9 = 114 460 three-byte events per host block are accepted; beyond that (or fewer if large SysEx precede) they **can** be dropped and are counted — A-44.
- Raw other events and core Note-Ons: written while `free − bytes ≥ 18 432 + 432`, i.e. ≥ (C − 18 864)/9 = 114 412 three-byte events per host block; beyond that they **can** be dropped and are counted. A refused Note-On marks nothing open, so its later core Note-Off is suppressed (no orphan, no stuck note), but the core still counts that voice toward its limits until it ends — A-44.
- Deferred input of zero-sample blocks: release-class events never dropped; non-release events can be evicted/refused beyond 8192 entries or 65 536 arena bytes, counted (D-SEQ-53).
- Copy to host: never drops (growth path instead, D-SEQ-54).

Processor timer (30 Hz, message thread): `if (stepDiscards_.update()) patternStore_.applyDiscardState(stepDiscards_.read())` (D-SEQ-32); playback status is consumed by the editor (`pollPlaybackStatus`).

### S-SEQ-1000602: M20 Parameters — `ParameterIds.h`, `LaneParameterTable.h`, `ParameterLayout.h/.cpp`, `ParameterReader.h/.cpp` (+ core part S-SEQ-407) (#13)

ID scheme: global IDs are plain camelCase; lane IDs are `lane<N>_<name>` with **N = 1..8** (user-visible lane numbers). All IDs use `juce::ParameterID{id, 1}` (version hint 1, required by AU/VST3 wrappers; bump only for newly added parameters). Display names: global as in S-SEQ-12 ("Thru", "Consume", "Chord Input Channel"); lane "Lane N <Name>" (e.g. "Lane 3 Swing"). Every parameter in the table is automatable (S-SEQ-12); there are no hidden/non-automatable host parameters except `bypass` (host bypass, also automatable per host convention). The parameter set is defined by spec S-SEQ-12; `bypass` is an extra host parameter outside the S-SEQ-12 count and is not persisted (D-SEQ-28).

| ID | Type (JUCE) | Range / choices (0-based index order) | Default (S-SEQ-20) | Unit / note |
|---|---|---|---|---|
| `thru` | `AudioParameterBool` | off/on | off | S-SEQ-303 |
| `consume` | `AudioParameterBool` | off/on | on | S-SEQ-303 |
| `chordInputChannel` | `AudioParameterInt` | 1..16 | 1 | MIDI channel, S-SEQ-302 |
| `lane<N>_<suffix>` | per row of `parameter_table::table()` | spec S-SEQ-12 / S-SEQ-20 | spec S-SEQ-20 | see [Lane parameter table](#lane-parameter-table) |
| `bypass` | `AudioParameterBool` | off/on | off | host bypass (S-SEQ-21); not saved in state/presets (D-SEQ-28) |

<a id="lane-parameter-table"></a>
**Lane parameter table (single source of truth).** `src/LaneParameterTable.h` holds one `parameter_table::Descriptor` row per lane parameter: `LaneParameter` id, ID suffix, display name, kind (`toggle`, `integer`, `choice`), range, `RawLaneParameterValues` slot, getter/setter on `LaneParameters`, and for choices the registry (names and persistence keys). Ranges and defaults come from `constants`, the registries and `LaneParameters{}`; the table contains no literals of its own. `ParameterLayout`, `ParameterReader`, `StateSerializer` (attributes, read, snapshot, apply) and `laneParameterId/Name` are loops over this table. Ranges, defaults and choice lists are **not** restated in this document; read the spec (S-SEQ-12, S-SEQ-20) or the table. Adding a lane parameter = new field in `LaneParameters` and `RawLaneParameterValues`, a `LaneParameter` enumerator, one table row. A `static_assert` (snapshot size) and `ParameterTests` (row order, unique suffixes, unique snapshot slots, default within range) catch a missing row. Choice *indices* equal enum values and are never renumbered; state files store `persistenceKey` strings, not indices (D-SEQ-34).

```cpp
// ParameterIds.h — the only place spelling global IDs; lane suffixes live in LaneParameterTable.h
namespace phu::plugin::parameter_ids {
inline constexpr std::string_view thru = "thru", consume = "consume", chordInputChannel = "chordInputChannel",
                                   bypass = "bypass";
enum class LaneParameter : std::uint8_t { /* order == table() row order; append only (D-SEQ-68) */ };
inline constexpr int laneParameterCount = /* number of enumerators */;
[[nodiscard]] juce::String laneParameterId(int laneIndex0, LaneParameter);   // "lane" + (laneIndex0+1) + "_" + suffix
[[nodiscard]] juce::String laneParameterName(int laneIndex0, LaneParameter); // "Lane 1 Follow Index"
inline constexpr int parameterVersionHint = 1;
}
// ParameterLayout.h
namespace phu::plugin {
[[nodiscard]] juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();   // [MT]
// ParameterReader.h — caches raw value pointers once; read() is lock-free
class ParameterReader {
public:
    explicit ParameterReader(juce::AudioProcessorValueTreeState&);  // [MT] getRawParameterValue for each ID (jassert non-null)
    [[nodiscard]] arpeggiator::ParameterSnapshot read() const noexcept;   // [RT] relaxed atomic loads, round to int
private:
    std::atomic<float>* thru_; std::atomic<float>* consume_; std::atomic<float>* chordInputChannel_;
    std::array<std::array<std::atomic<float>*, parameter_ids::laneParameterCount>, sequencing::constants::lanes::laneCount> lanes_;
};
}
```

Values are read **once per block** (D-SEQ-21): a parameter change becomes visible at offset 0 of the next processed block; the core's S-SEQ-11 rules then decide when it takes effect. Sample-accurate automation inside a block is not used (JUCE does not provide it for APVTS).

### S-SEQ-1000603: M21 Pattern store — `PatternStore.h/.cpp` (+ core part S-SEQ-408) (#14)

Owner of all non-parameter state on the non-audio side and the single producer of `PatternSnapshot` for the audio thread (D-SEQ-32).

```cpp
namespace phu::plugin {
class PatternStore : public juce::ChangeBroadcaster {     // change messages delivered async on the message thread
public:
    PatternStore();                                        // default document, snapshot published
    // [MT/any non-audio thread] Every mutator: lock mutex_, mutate document_, publish snapshot, sendChangeMessage().
    void setStepEnabled(int lane, int step, bool enabled);
    void setStepValue(int lane, int step, sequencing::VelocityMode, int value);
    sequencing::TextGridParseResult setTextGridText(int lane, std::string text);   // result drives red marking
    void setLaneColor(int lane, arpeggiator::LaneColor);
    // [MT] processor timer, from the audio->message StepDiscardState triple buffer (D-SEQ-32): document_.applyDiscardState
    // resets only slots not edited after the discard, acknowledges the lane's discard revision, publishes.
    void applyDiscardState(const arpeggiator::StepDiscardState&);
    // state/preset load (D-SEQ-52): the new document gets revision > every revision published so far; returns the
    // published snapshot so the caller can embed it in the processor's PendingState.
    arpeggiator::PatternSnapshot replaceDocument(arpeggiator::PatternDocument);
    [[nodiscard]] arpeggiator::PatternDocument copyDocument() const;   // state/preset save, editor refresh
    // Audio-thread consumer side ONLY (update()/read()).
    [[nodiscard]] sequencing::TripleBuffer<arpeggiator::PatternSnapshot>& audioSide() noexcept;
private:
    void publishLocked();                                  // toAudio_.write(document_.makeSnapshot())
    mutable std::mutex mutex_;                             // never touched by the audio thread
    arpeggiator::PatternDocument document_;
    sequencing::TripleBuffer<arpeggiator::PatternSnapshot> toAudio_;
};
}
```

Step-data edit latency: an edit is visible to the audio thread at the next block start after `publish()`; the core treats it like a parameter change (step data is read at trigger time, S-SEQ-11). Every snapshot carries `documentRevision` (monotonic, D-SEQ-32); the core ignores snapshots older than the one it holds.

**#12 stub vs #14** (S-SEQ-9): #12 ships `src/PatternStore.h/.cpp` with exactly this minimal API — `PatternStore()` (default `PatternDocument`, revision 1, snapshot published), `TripleBuffer<PatternSnapshot>& audioSide() noexcept`, `void applyDiscardState(const StepDiscardState&)` (stub: no-op; the core keeps masking until acknowledged, D-SEQ-32) — and no `ChangeBroadcaster` base. #14 keeps these three signatures unchanged, replaces `PatternStore.cpp`, adds the `juce::ChangeBroadcaster` base, the mutex, all mutators, `replaceDocument`, `copyDocument`, and the real `applyDiscardState`.

**#14 implementation status (deviations)**: `PatternStore` has the mutex-protected mutators, `replaceDocument` (returns void; adopts the loaded lanes via `setLane` so the published revision stays monotonic) and `copyDocument`. Every mutation publishes `document_.makeSnapshot()` into `toAudio_` (`TripleBuffer<PatternSnapshot>`, M18); `processInternal` calls `audioSide().update()` once per block and hands a new snapshot to `core_.setPatterns`. Still missing: `applyDiscardState` (the core keeps masking discarded slots, D-SEQ-32, but the editor/document do not reset them yet); `PatternDocument` has no `applyDiscardState` and offers `enforceStepCountInvariant` (I-1 on load). State apply writes APVTS directly on the calling thread; the generation-guarded atomic hand-off of D-SEQ-52 (`PendingState`) is not implemented yet. `PresetManager` lists user presets only (no factory presets before #16) and takes an optional folder for tests. `fromValueTree` reports `loadedWithClamping` over `migrated` when both apply.

### S-SEQ-1000604: M22 State, presets, versioning — `StateSerializer`, `StateMigration`, `PresetManager` (#14)

**Format (D-SEQ-34)** — JUCE `ValueTree` serialized as XML (S-SEQ-13). Same schema for host state and preset files; `kind` distinguishes them. Host state is stored with `AudioProcessor::copyXmlToBinary` (VST3 state); preset files are UTF-8 XML text.

```xml
<PhuSequential formatVersion="1" kind="state">            <!-- kind: "state" | "preset" -->
  <PresetInfo name="Basic Up"/>                            <!-- presets only; ignored in state -->
  <Global thru="0" consume="1" chordInputChannel="1"/>
  <LaneOrder order="1,2,3,4,5,6,7,8"/>                     <!-- optional (D-SEQ-65): lane numbers by display position; invalid → ascending -->
  <Lane index="1" mute="0" latch="0" restartMode="never" restartQuantize="nextStep" inputMode="chordFollow" followIndex="0" followChannel="1"
        outputChannel="1" transpose="0" gate="100" timingSource="baseTiming" baseTiming="1/16"
        subdivision="straight" swing="0" stepCount="16" velocityMode="incoming" color="#4FC3F7" name="">   <!-- name: optional, ≤ 24 chars (D-SEQ-65) -->

    <TextGrid text="1/8t, 1/8., 1/4" applied="1/8t, 1/8., 1/4"/>   <!-- text: as typed; applied: last valid (D-SEQ-9) -->
    <Steps on="1,1,1,…(64)" byStep="100,…(64)" deltaByStep="0,…(64)" relative="100,…(64)"/>
  </Lane>
  <!-- … Lane index 2..8 … -->
</PhuSequential>
```

Rules:
- Attribute names = parameter suffixes (S-SEQ-1000602); choice values = registry `persistenceKey` (base timing: its name, e.g. `1/16`); booleans `0/1`; ints decimal; color `#RRGGBB`. `<Steps>` has one CSV attribute per velocity mode with `usesStepValues` (named by `persistenceKey`) plus `on`; always 64 values.
- Lane attributes are read through `parameter_table::table()` (S-SEQ-1000602): a missing attribute reads as the default; a malformed, unknown or reserved value (S-SEQ-409) reads as the default and sets the clamping flag. New attributes are optional additions (D-SEQ-65, D-SEQ-68): `formatVersion` stays 1.
- `LaneOrder` and the lane `name` are optional additions (D-SEQ-65): missing → ascending order / empty name, so `formatVersion` stays 1 (no migration step); older plugin versions ignore them (unknown fields). Both are written by `StateSerializer` for state and presets alike.
- `bypass` is never written (D-SEQ-28). Lane color is state only, not a parameter (S-SEQ-12).
- **Load** (`StateSerializer::load`): parse → root tag/`formatVersion` attribute missing or XML unparsable → `rejectedCorrupt`; `formatVersion > current` → `rejectedNewerVersion`; both fall back to the S-SEQ-20 default state (S-SEQ-13) and are reported (no exception escapes). `formatVersion < current` → apply the migration chain one version at a time → `migrated`. Then read every known field: unknown attributes/children ignored; missing fields → S-SEQ-20 default; unparsable or out-of-range values → clamped (numeric) or default (keys) → `loadedWithClamping`. CSV with fewer than 64 values → remaining defaults; more → ignored. `applied` is re-parsed; invalid → empty grid. Then I-1 is enforced against the loaded effective step count.
- **Apply** (D-SEQ-52, atomic): `setStateInformation` / preset load may run on the message thread or another non-audio host thread. It parses into one `PluginStateData`, then under `stateMutex_`: `patterns = patternStore_.replaceDocument(document)`; `generation = ++stateGeneration_`; `latestStateGeneration_.store(generation, release)`; `pendingState_.write({generation, parameters, patterns})` — one complete versioned snapshot (parameters + patterns) for the audio thread, which adopts both together at the start of its next host block (S-SEQ-1000601 step 1; no reset; S-SEQ-11 timing applies) and uses the snapshot's parameters until APVTS has caught up. APVTS and UI are updated separately by `syncParametersToApvts(generation, parameters)`, run on the message thread (via `juce::MessageManager::callAsync`, or directly when already on the message thread). JUCE does not guarantee that callbacks posted from different threads run in posting order, so every callback carries its generation `g` and is generation-guarded: (1) if `g < latestStateGeneration_.load(acquire)` or `g <= apvtsAppliedGeneration_` → return immediately (superseded; the newer callback will sync); (2) otherwise run `param->setValueNotifyingHost(param->convertTo0to1(value))` for all parameters, set `apvtsAppliedGeneration_ = g`; (3) advance `parametersSyncedGeneration_` monotonically by CAS-max (`cur = load(); while (cur < g && !compare_exchange_weak(cur, g, release, relaxed)) {}`), so it can never move backwards. A stale callback therefore can neither overwrite newer APVTS values nor lower the synced generation. A later host automation value wins only after that sync, never by mixing old and new state within one block. No claim of "any thread" safety is made beyond this: `stateMutex_` serializes concurrent producers, `PatternStore` has its own mutex, and the audio thread only reads triple buffers. `getStateInformation` reads `APVTS::copyState()` (JUCE: thread-safe) and `PatternStore::copyDocument()` (mutex).

```cpp
namespace phu::plugin {
enum class StateKind : std::uint8_t { state, preset };
enum class LoadOutcome : std::uint8_t { loaded, migrated, loadedWithClamping, rejectedNewerVersion, rejectedCorrupt };
struct PluginStateData {                                     // JUCE-free payload
    arpeggiator::SequencerConfiguration parameters = arpeggiator::defaultSequencerConfiguration();
    arpeggiator::PatternDocument document;
};
struct LoadResult { LoadOutcome outcome; PluginStateData data; };   // data = defaults when rejected

// StateMigration.h — one function per version step: tree in version v -> version v+1.
using MigrationFunction = juce::ValueTree (*)(juce::ValueTree);
// Production chain; index v-1 migrates v -> v+1. Empty while currentFormatVersion == 1.
[[nodiscard]] std::span<const MigrationFunction> productionMigrations() noexcept;
// Chain injectable so tests can exercise migration with a synthetic old version (issue #14).
[[nodiscard]] std::optional<juce::ValueTree> migrateToVersion(juce::ValueTree, int targetVersion,
                                                              std::span<const MigrationFunction> chain);

// StateSerializer.h  [MT]
[[nodiscard]] juce::ValueTree toValueTree(const PluginStateData&, StateKind, const juce::String& presetName = {});
[[nodiscard]] LoadResult fromValueTree(const juce::ValueTree&,
                                       std::span<const MigrationFunction> chain = productionMigrations(),
                                       int currentVersion = sequencing::constants::state::currentFormatVersion);
[[nodiscard]] LoadResult fromXmlText(const juce::String&);
[[nodiscard]] PluginStateData captureState(const juce::AudioProcessorValueTreeState&, const PatternStore&);
void applyState(const PluginStateData&, juce::AudioProcessorValueTreeState&, PatternStore&);

// PresetManager.h  [MT]
struct PresetInfo {
    juce::String name;
    bool isFactory = false;
    int factoryIndex = -1;          // into the BinaryData factory list
    juce::File file;                // user presets
};
class PresetManager {
public:
    PresetManager(juce::AudioProcessorValueTreeState&, PatternStore&);
    [[nodiscard]] static juce::File userPresetDirectory();   // userApplicationDataDirectory/phu/phu-sequential/Presets
    [[nodiscard]] std::vector<PresetInfo> listPresets() const; // factory (fixed order) then user (*.phuseq, case-insensitive name order)
    LoadOutcome loadPreset(const PresetInfo&);                // same path as state load (fromXmlText + applyState)
    bool saveUserPreset(const juce::String& name);            // kind="preset"; file name sanitized; overwrites same name
    LoadOutcome loadNext();                                   // wraps around listPresets()
    LoadOutcome loadPrevious();
    [[nodiscard]] juce::String currentPresetName() const;     // last loaded/saved name; "" initially; no dirty tracking
};
}
```

D-SEQ-35: user presets are `*.phuseq` files in `juce::File::userApplicationDataDirectory/phu/phu-sequential/Presets` (created on first save). Host program API is not used (`getNumPrograms() == 1`). A rejected preset load (newer version / corrupt) applies the S-SEQ-20 default state exactly like a rejected host-state load (S-SEQ-13 makes no exception for presets) and the editor shows the outcome (D-SEQ-47).

### S-SEQ-1000605: M23 Editor — `src/editor/*` (+ core part S-SEQ-409) (#15)

```cpp
namespace phu::plugin::editor {
class PluginEditor final : public juce::AudioProcessorEditor, private juce::Timer, private juce::ChangeListener {
public:
    explicit PluginEditor(SequentialAudioProcessor&);   // size defaultWidth x defaultHeight, resizable with limits (D-SEQ-36)
    void resized() override;
    void paint(juce::Graphics&) override;
private:
    void timerCallback() override;                       // statusRefreshHz: pollPlaybackStatus, recompute layouts/scale
    void changeListenerCallback(juce::ChangeBroadcaster*) override;   // PatternStore changed: refresh lanes
    SequentialAudioProcessor& processor_;
    EditorLookAndFeel lookAndFeel_;
    GlobalBar globalBar_;
    juce::Viewport laneViewport_;                         // vertical scrolling of the 8 rows (S-SEQ-14)
    juce::Component laneContainer_;
    std::array<std::unique_ptr<LaneRow>, sequencing::constants::lanes::laneCount> laneRows_;
    juce::ScrollBar stepAreaScrollBar_{false};            // ONE horizontal bar shared by all step areas (S-SEQ-14)
    arpeggiator::DisplayScale scale_;
};
class GlobalBar : public juce::Component {               // Thru, Consume (toggle + ButtonAttachment),
    // Chord Input Channel (ComboBox 1..16 + attachment), preset browser: name label, ◂ ▸, Save…, Load… (PresetManager)
};
class LaneRow : public juce::Component {                 // height laneRowHeight
    // LaneControlStrip | (TextGridField above StepDisplay) ; lane number badge in lane color
};
class LaneControlStrip : public juce::Component {
    // Mute, Solo, Latch (toggles; Solo is runtime-only and Shift-click isolates one lane); Input Mode (combo);
    // Follow Index (shown in Chord Follow) / Follow Channel (shown in
    // Channel) (D-SEQ-46); Output Channel; Transpose; Gate; Timing Source (2-segment switch "Base | Grid");
    // Base Timing, Subdivision, Swing, Step Count (disabled while Timing Source = Text Grid, S-SEQ-14); Velocity Mode;
    // LaneColorPicker. All via APVTS attachments created from parameter_ids.
};
class StepDisplay : public juce::Component {
    // Draws steps at DisplayScale geometry (x offset = scrollbar position); pads: on = lane color, off = neutral
    // (S-SEQ-14); velocity drag bar per step: range = velocityModeDefinition(mode).stepValueRange, value shown while
    // dragging, disabled when !usesStepValues; click pad -> PatternStore::setStepEnabled; drag -> setStepValue.
    // Playback indicator: amber frame on LaneStatus::currentStepIndex while running.
};
class TextGridField : public juce::Component {
    // juce::TextEditor; on every text change: PatternStore::setTextGridText; for each result.errors entry draw a
    // red overlay over the character range [textBegin, textEnd) (TextEditor::getTextBounds(Range)) (S-SEQ-503).
    // Editable regardless of Timing Source (S-SEQ-14). An empty applied grid shows a "no grid" placeholder (D-SEQ-9).
};
class LaneColorPicker : public juce::Component {
    // Swatch button; click opens juce::CallOutBox with juce::ColourSelector (no alpha); change ->
    // PatternStore::setLaneColor(lane, rgb). Affects only this lane (S-SEQ-14).
};
}
```

Editor rules:
- **Thread**: message thread only. Reads parameters through attachments; reads/writes pattern data only via `PatternStore` (mutex, never the audio thread); reads playback through `pollPlaybackStatus` (wait-free). No editor code runs on the audio thread; closing the editor never affects audio (S-SEQ-17).
- **Scale** (S-SEQ-14): each timer tick and on parameter/document change, build `makeActiveGridLayout(lane params read from APVTS, applied grid)` for 8 lanes → `computeDisplayScale(layouts, stepAreaWidth)`; if `contentWidthPixels > stepAreaWidth`, the shared scrollbar is visible.
- **Size** (D-SEQ-36): default 1280×820, min 1000×420, max 3840×2400, `setResizable(true, true)` + `setResizeLimits`. Rows are fixed height (`laneRowHeight` 140 px), so 8 rows = 1120 px and the viewport scrolls vertically below that. Step-area width = editor width − `controlStripWidth` (148 px, from the sketch) − margins; minimum step width 16 px (D-SEQ-37).
- Colors: lane palette from `constants::colors::defaultLanePalette` (S-SEQ-20); neutral off-step color and amber indicator are `EditorLookAndFeel` colours (UI only, not spec constants).

Implementation notes (#15), deviations from the sketch above:
- `PluginEditor` stays a global-namespace class in `src/` (as `PluginProcessor`); the other classes live in `phu::plugin::editor`, files in `src/editor/`. `LaneControlStrip` is a helper (not a `Component`) that owns the controls and adds them to its `LaneRow`; `LaneColorPicker` shares its file; `EditorLookAndFeel` is header-only. Chord Input Channel is a bar slider (`ComboBoxParameterAttachment` maps indices, which is wrong for int parameters). The Base button sits left of the Base Timing control and the Grid button left of the text grid field (equal width, Grid directly below Base). The lane command selector below M/S/L executes reverse, one-step left/right rotation, invert, clear and fill via `LaneEditHistory`; the input-dependent pattern generators are visible but disabled.
- All geometry (margins, control heights, row regions, step-area width) is computed in `editor/EditorLayout.h` from `constants::editor`; no pixel values elsewhere.
- Position indicator: `PluginProcessor::currentStepIndex(lane)` (relaxed atomics written after each block from `SequencerCore::playbackStatus()`), polled by the editor timer; the TripleBuffer-based `pollPlaybackStatus` is still planned.
- `PresetManager` is owned by `PluginProcessor` (preset name survives editor close).

#### S-SEQ-1060501: Donation support (D-SEQ-67, spec S-SEQ-1401)

- **`lib/sequencing/Constants.h`**: `constants::donation::url` (the only definition of the `DonationUrl`, REQ-SEQ-140022). **`src/editor/DonationInfo.h`**: `openDonationPage()`, which calls `juce::URL(donationUrl).launchInDefaultBrowser()`. Message thread only; never called from `processBlock` (REQ-SEQ-140031).
- **`SupportLink`** (`src/editor/SupportLink.h/.cpp`): `juce::HyperlinkButton` subclass (empty URL; click runs an injected callback), text "♥ Support development", placed by `PluginEditor::resized` in a footer strip (`layout::footerHeight`) below the lane viewport (REQ-SEQ-140023/REQ-SEQ-140024). Footer height is a `constants::editor` value added to the computed window content height; no pixel literals elsewhere.
- **`AboutPanel`** (`src/editor/AboutPanel.h/.cpp`): non-modal `juce::Component` shown as an overlay child of `PluginEditor` (not `DialogWindow`, so no modal loop; REQ-SEQ-140026/REQ-SEQ-140029). Shows plugin name, version (`JucePlugin_VersionString`), thank-you text and a Donate button calling `openDonationPage()` (REQ-SEQ-140028/REQ-SEQ-140029). Closed by a Close button or Escape.
- **About button**: added to `GlobalBar` (REQ-SEQ-140025) and toggles the panel's visibility.
- None of these components touch APVTS, `PatternStore` or the processor (REQ-SEQ-140030), so no state, preset or format-version change.

### S-SEQ-1000606: M24 Factory presets — `presets/factory/*.phuseq` (#16)

Embedded via the conditional `SequentialFactoryPresets` binary-data target of S-SEQ-1000802 (globbed `presets/factory/*.phuseq`; file order = list order, sorted by a numeric file-name prefix `NN-Name.phuseq`). `juce_add_binary_data` fails with an empty source list, so the target is only created when at least one preset exists; otherwise `PHU_HAS_FACTORY_PRESETS=0` and `PresetManager` exposes an empty factory list (`#if PHU_HAS_FACTORY_PRESETS`). Hence #4 and every issue before #16 build without preset files. Each file is `kind="preset"`, `formatVersion` = current, contains every field (no clamping/migration on load — tested). Planned set (S-SEQ-13 "useful built-in presets"; content authored in #16 with a one-line description in `presets/factory/README.md`):

| File | Content |
|---|---|
| `01-Init.phuseq` | exactly S-SEQ-20 defaults |
| `02-Basic-Up.phuseq` | lanes 1–4 chord-follow index 0..3, 1/16, step count 4, lane *k* has only step *k* on → 4-note up arpeggio |
| `03-Channel-Bass.phuseq` | lane 1 channel mode (follow channel 2), 1/8, transpose −12, by-step accents |
| `04-Text-Grid-Rhythm.phuseq` | lane 1 text grid `1/8., 1/8., 1/8` with delta velocity |
| `05-Multi-Lane-Layered.phuseq` | several lanes with different step counts (polymetric), output channels 1–3 |


**Restart controls (S-SEQ-409, D-SEQ-68).** `LaneControlStrip` adds two `juce::ComboBox` controls next to the Latch button, attached via `ComboBoxAttachment` to `lane<N>_restartMode` (label "Restart") and `lane<N>_restartQuantize` (label "At"); the quantize box is disabled while the mode is `Never`. Open point: width at the 1000 px minimum editor width (D-SEQ-36) must be verified in the visual check; fallback is one combined popup.

**Lane header, name and display order (S-SEQ-408, S-SEQ-14, D-SEQ-65).** `LaneControlStrip` gets a header at the left, above the M/S/L buttons: `LaneRow` paints the number badge (lane color); the strip holds a `juce::TextEditor` for the name (placeholder `"Lane N"`, 24 chars max; commit on Return/focus loss as `SetLaneName` via `executeCoalesced("laneName"+lane)`) and Move Up/Down buttons beside the color picker. `PluginEditor` lays out rows by `LaneOrder` (display position → lane index); each `LaneRow` still binds to its lane index (APVTS attachments, solo, step display), so a move only re-lays out the rows — no parameter is written, no audio-thread path. Dragging the badge (handled by `LaneRow` `mouseDown`/`mouseUp`; the drop is the vertical row offset of the release point, no `DragAndDropContainer`) and the Up/Down buttons both call `PluginEditor::moveLaneTo`, which executes `MoveLaneCommand(from, to)` through `LaneEditHistory::moveLane`. `LaneEditHistory` also implements `LaneOrderAccess` (reads/writes the order in `PatternStore`/`PatternDocument`; the order is part of the document hand-off, but the audio thread never reads it) and offers `moveLane(from, to)`; undo/redo and clearing after state load (A-47) apply as for lane commands; `PluginEditor` refreshes the layout when the order changes (undo/redo, state or preset load).
---

### S-SEQ-1000607: M26/M27 adapter part — `LaneStateSerializer`, `LaneEditHistory` (implemented, #41/#43)

`laneToValueTree(LaneState, laneIndex)` / `laneFromValueTree(tree, laneIndex)` (`src/LaneStateSerializer.h`, S-SEQ-2202; implemented in `StateSerializer.cpp`, which owns the shared field readers) plus `captureLaneState`/`applyLaneState` (APVTS with host notification, D-SEQ-55) are free functions in `phu::plugin` reusing the M22 per-lane serialization (one child per lane, same format version/migration as state and presets). The processor owns one `LaneEditHistory` (`src/LaneEditHistory.h`): a `LaneStateAccess` over `PatternStore` + APVTS that also owns the `sequencing::UndoManager` and the `LaneCommandRegistry`, with coalescing for drags/typing/colour selection (`executeCoalesced` + `endGesture`). Editor edits of pattern data (step on/velocity, text grid, lane colour) go through `LaneCommand`s on the message thread (D-SEQ-55); Ctrl/Cmd+Z and Ctrl/Cmd+Shift+Z / Ctrl+Y and the Undo/Redo buttons in the global bar (enabled via `canUndo()`/`canRedo()`) undo/redo. Parameter widgets (mute, latch, sliders, combos) still use APVTS attachments and are not recorded in the history (deviation from S-SEQ-2407, host automation is not recorded either, A-47). After `setStateInformation`/preset load the undo history is cleared (A-47). Lane copy/paste (S-SEQ-240205, D-SEQ-64): `LaneEditHistory` owns one `LaneClipboard` (`src/LaneClipboard.h`, header-only, message thread only: `std::optional<LaneState>`, `copy(const LaneState&)`, `bool hasContent()`, `const LaneState* get()`) and exposes `copyLane(lane)` / `pasteLane(lane)`; it is session-local, never serialized and not cleared by state/preset load. The lane control strip (M23) offers Copy and Paste as items of the per-lane "Lane commands" combo (Paste disabled while `!hasContent()`). "Fill random...", "Arithmetic sequence..." and "Euclidean pattern..." (S-SEQ-240202) open a `CommandParameterPanel` call-out (integer sliders + Apply; the FillRandom seed is pre-filled with a fresh random value) and execute the command through `LaneEditHistory::execute`; "Arithmetic sequence..." is disabled while the lane's velocity mode is Incoming. "Random grid..." (S-SEQ-240202, D-SEQ-66) opens a `RandomGridPanel` call-out (`src/editor/RandomGridPanel.h/.cpp`): target-length combo (4/1, 2/1 and every S-SEQ-502 value), entry-count slider (1–64), a 7 × 3 toggle matrix (denominator × plain/dotted/triplet; default all plain values on), seed field (fresh random value per opening) and Apply. Every input change calls `checkRandomGrid`; a failure shows its reason text in the panel and disables Apply, otherwise Apply calls `LaneEditHistory::execute("RandomGrid", lane, args)`.

---

### S-SEQ-1000608: M28 Host trace — `HostTrace.h/.cpp`, `processPluginBlock` (debugging aid, D-SEQ-61)

Purpose: record what a real host feeds the plugin (block size, sample rate, transport incl. loop points, input MIDI) together with the produced output, and replay it offline in a test, so host-specific timing bugs (start/stop, loop wrap D-SEQ-59, rounding D-SEQ-60) can be reproduced deterministically.

- **Block step**: `processPluginBlock(BlockEngine&, const ParameterReader&, TripleBuffer<PatternSnapshot>&, MidiBuffer&, numSamples, transport, sampleRate, bypassed)` (`src/BlockEngine.h`) is the single per-block entry used by `PluginProcessor::processInternal` *and* by the replay: parameters → `buildConfiguration` → pattern snapshot → `BlockEngine::process`. Replay therefore exercises the same code path as the plugin.
- **Recorder** (`HostTraceRecorder`, RT side): fixed-capacity SPSC ring of `HostTraceRecord`s; `beginBlock` / `addMidi` / `endBlock` never allocate or lock. A block is published only in `endBlock`; if it does not fit it is dropped as a whole and counted (`droppedBlocks()`).
- **Writer** (`HostTraceFileWriter`, message thread, `juce::Timer`): drains every 250 ms and appends to a text file; it writes an `S` line (base64 plugin state from `getStateInformation`) before the drained records whenever the state changed. Default file: `<Documents>/phu-sequential/host-traces/trace-YYYYMMDD-HHMMSS.txt`.
- **Format v1** (line based, `classic` locale, doubles at `max_digits10`): `B numSamples sampleRate bypassed isPlaying hasPpq ppq bpm isLooping loopStart loopEnd`, then `I offset hex` (host input) and `O offset hex` (plugin output) of that block; `S base64`; `#` comments (incl. `# dropped blocks n`). `parseHostTrace` returns blocks plus the first malformed line.
- **Build switch**: CMake option `PHU_ENABLE_HOST_TRACE` (default `OFF`) defines `PHU_HOST_TRACE=1` for the plugin target only; release builds contain no recorder.
- **Replay tool**: hidden Catch2 test `[.host-trace-replay]` in `SequentialAdapterTests` reads `PHU_HOST_TRACE_FILE`, replays all blocks, compares output to the recorded output and writes `<file>.report.txt` (transport changes/jumps, every event with bar/beat, 1/16 grid deviation of note-ons in samples, note lengths with `SHORT` marker, `MISMATCH` lines).
- **Regression fixtures**: default-suite `[host-trace-regression]` cases reuse the replay path with checked-in captures copied by CMake from `tests/fixtures/host-traces/`. Their oracle is independent of recorded output (D-SEQ-70; S-SEQ-11); fixture provenance and test status are documented in `tests/README.md`.
- **Limitation**: state is captured per flush, so parameter edits/automation between two flushes are attributed to the next flush (replay may then mismatch around that point).
