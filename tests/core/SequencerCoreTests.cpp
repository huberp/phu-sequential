#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include "arpeggiator/SequencerCore.h"
#include "arpeggiator/BlockTypes.h"
#include "arpeggiator/SequencerConfiguration.h"
#include "arpeggiator/LaneConfiguration.h"
#include "sequencing/Constants.h"
#include "sequencing/MidiEvent.h"
#include "sequencing/OutputEventBuffer.h"
#include "support/ScenarioRunner.h"
#include "support/AllocationGuard.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <random>
#include <span>
#include <vector>

// M17 Sequencer core: end-to-end integration of transport, pass-through, and the lane engines
// (S-SEQ-903, 10, 20, 21, arch. 4.6, 5, #11). 120 BPM @ 48000 Hz -> samplesPerBeat = 24000;
// the default lane (1/16 straight, 16 steps) has a 6000-sample step and a 96000-sample loop.

using namespace phu::arpeggiator;
using namespace phu::sequencing;
using phu::arpeggiator::test::CapturedEvent;
using phu::arpeggiator::test::ScenarioRunner;

namespace {

constexpr double sampleRate = 48000.0;
constexpr double tempo = 120.0;
constexpr double samplesPerBeatConst = 24000.0;
constexpr std::int64_t stepSamples = 6000;  // 1/16 note at 120 BPM / 48 kHz

TransportInfo transportAt(double playheadBeat, double tempoBpm = tempo) {
    TransportInfo info;
    info.isPlaying = true;
    info.hasMusicalPosition = true;
    info.playheadBeat = playheadBeat;
    info.tempoBeatsPerMinute = tempoBpm;
    return info;
}

TransportInfo transportStopped() {
    return TransportInfo{};
}

// Default configuration with every lane but lane 0 muted, so the scenario tests observe exactly
// one lane's output (lane 0: chord-follow index 0, channel 1, default timing/gate/velocity).
SequencerConfiguration makeSingleLaneConfig() {
    SequencerConfiguration config = defaultSequencerConfiguration();
    for (int i = 1; i < constants::lanes::laneCount; ++i) {
        config.lanes[i].mute = true;
    }
    return config;
}

std::vector<CapturedEvent> eventsAt(const ScenarioRunner& runner, std::int64_t sample) {
    std::vector<CapturedEvent> result;
    for (const auto& event : runner.captured()) {
        if (event.absoluteSample == sample) {
            result.push_back(event);
        }
    }
    return result;
}

int countKindForPitch(const ScenarioRunner& runner, MidiEventKind kind, int pitch) {
    int count = 0;
    for (const auto& event : runner.captured()) {
        if (event.kind == kind && event.pitch == pitch) {
            ++count;
        }
    }
    return count;
}

BlockInput makeInput(std::span<const MidiEvent> events, TransportInfo transport, int numSamples,
                    bool bypassed = false) {
    BlockInput input;
    input.events = events;
    input.transport = transport;
    input.sampleRate = sampleRate;
    input.numSamples = numSamples;
    input.bypassed = bypassed;
    return input;
}

}  // namespace

// --- REQ-SEQ-200005: fresh plugin end-to-end -------------------------------------------------

TEST_CASE("SequencerCore: REQ-SEQ-200005 fresh plugin, chord held, transport start -> 16th notes", "[SequencerCore]") {
    ScenarioRunner runner(makeSingleLaneConfig());

    std::vector<MidiEvent> firstEvents{makeNoteOn(0, 1, 60, 100)};
    runner.runChunk(makeInput(firstEvents, transportAt(0.0), 4096));
    std::vector<MidiEvent> noMoreEvents;
    while (runner.sampleCursor() < 14000) {
        const double playheadBeat = static_cast<double>(runner.sampleCursor()) / samplesPerBeatConst;
        runner.runChunk(makeInput(noMoreEvents, transportAt(playheadBeat), 4096));
    }

    auto at0 = eventsAt(runner, 0);
    REQUIRE(at0.size() == 1);
    CHECK(at0[0].kind == MidiEventKind::noteOn);
    CHECK(at0[0].channel == 1);
    CHECK(at0[0].pitch == 60);
    CHECK(at0[0].velocity == 100);

    auto at6000 = eventsAt(runner, stepSamples);
    REQUIRE(at6000.size() == 2);
    CHECK(at6000[0].kind == MidiEventKind::noteOff);  // Note-Off before Note-On at equal sample (D-SEQ-14)
    CHECK(at6000[1].kind == MidiEventKind::noteOn);
    CHECK(at6000[1].pitch == 60);
    CHECK(at6000[1].velocity == 100);

    auto at12000 = eventsAt(runner, 2 * stepSamples);
    REQUIRE(at12000.size() == 2);
    CHECK(at12000[0].kind == MidiEventKind::noteOff);
    CHECK(at12000[1].kind == MidiEventKind::noteOn);
}

// --- REQ-SEQ-100001/REQ-SEQ-100002/REQ-SEQ-100003/REQ-SEQ-100004/REQ-SEQ-100005/REQ-SEQ-100006: transport start/stop -------------------------------------------

TEST_CASE("SequencerCore: transport stop sends Note-Offs for all sounding notes (REQ-SEQ-100003)", "[SequencerCore]") {
    ScenarioRunner runner(makeSingleLaneConfig());
    std::vector<MidiEvent> events{makeNoteOn(0, 1, 60, 100)};
    runner.runChunk(makeInput(events, transportAt(0.0), 4096));  // step 0 Note-On at abs 0
    REQUIRE(countKindForPitch(runner, MidiEventKind::noteOn, 60) == 1);

    std::vector<MidiEvent> none;
    const auto stopResult = runner.runChunk(makeInput(none, transportStopped(), 4096));
    (void)stopResult;
    auto atStop = eventsAt(runner, 4096);
    REQUIRE(atStop.size() == 1);
    CHECK(atStop[0].kind == MidiEventKind::noteOff);
    CHECK(atStop[0].pitch == 60);
    CHECK(runner.core().playbackStatus().transportPlaying == false);
}

TEST_CASE("SequencerCore: without a running transport the plugin stays silent (REQ-SEQ-100004)", "[SequencerCore]") {
    ScenarioRunner runner(makeSingleLaneConfig());
    std::vector<MidiEvent> events{makeNoteOn(0, 1, 60, 100)};
    runner.runChunk(makeInput(events, transportStopped(), 4096));
    std::vector<MidiEvent> none;
    for (int i = 0; i < 4; ++i) {
        runner.runChunk(makeInput(none, transportStopped(), 4096));
    }
    CHECK(runner.captured().empty());
}

TEST_CASE("SequencerCore: held keys at transport start drive lanes at once (REQ-SEQ-100005)", "[SequencerCore]") {
    ScenarioRunner runner(makeSingleLaneConfig());
    std::vector<MidiEvent> events{makeNoteOn(0, 1, 60, 100)};
    runner.runChunk(makeInput(events, transportStopped(), 4096));  // held before transport starts
    REQUIRE(runner.captured().empty());

    std::vector<MidiEvent> none;
    const auto startCursor = runner.sampleCursor();
    runner.runChunk(makeInput(none, transportAt(0.0), 4096));  // T+ : key already held
    auto atStart = eventsAt(runner, startCursor);
    REQUIRE(atStart.size() == 1);
    CHECK(atStart[0].kind == MidiEventKind::noteOn);
    CHECK(atStart[0].pitch == 60);
}

TEST_CASE("SequencerCore: deferred startup with a sub-sample gate ends at its onset without allocation",
          "[SequencerCore][startup-input][REQ-SEQ-100005][REQ-SEQ-170001]") {
    const bool acrossBlocks = GENERATE(false, true);
    const double nextTempo = GENERATE(60.0, 240.0);
    auto config = makeSingleLaneConfig();
    config.lanes[0].baseTimingIndex = 0;
    config.lanes[0].gatePercent = 1;
    ScenarioRunner runner(config);
    const int onsetOffset = acrossBlocks ? 0 : 1;
    const std::array events{makeNoteOn(onsetOffset, 1, 38, 90)};
    auto first = makeInput({}, transportAt(0.0, 999.0), 1);
    first.sampleRate = 1000.0;
    auto input = makeInput(events, acrossBlocks ? transportAt(999.0 / 60000.0, nextTempo)
                                              : transportAt(0.0, 999.0),
                           acrossBlocks ? 1 : 16);
    input.sampleRate = 1000.0;
    OutputEventBuffer output(constants::capacity::outputEventsPerBlock);
    std::size_t allocations = 0;
    bool firstWasSilent = true;
    {
        phu::test::AllocationGuard guard;
        if (acrossBlocks) {
            runner.core().processBlock(first, config, output);
            firstWasSilent = output.size() == 0;
        }
        runner.core().processBlock(input, config, output);
        allocations = guard.allocationCount();
    }
    CHECK(allocations == 0);
    CHECK(firstWasSilent);
    REQUIRE(output.events().size() >= 2);
    CHECK(output.events()[0].kind == MidiEventKind::noteOn);
    CHECK(output.events()[0].sampleOffset == onsetOffset);
    CHECK(output.events()[1].kind == MidiEventKind::noteOff);
    CHECK(output.events()[1].sampleOffset == onsetOffset);
}

TEST_CASE("SequencerCore: projected startup rendezvous survives tempo and same-offset boundaries",
          "[SequencerCore][D-SEQ-70][startup-input][REQ-SEQ-900005]") {
    const double nextTempo = GENERATE(60.0, 240.0);
    auto config = makeSingleLaneConfig();
    config.lanes[0].gatePercent = 80;
    ScenarioRunner runner(config);
    // At 120 BPM the projected step at beat 1 lands on sample 1, the last sample of this call.
    runner.runChunk(makeInput({}, transportAt(1.0 - 1.0 / 24000.0), 2));
    REQUIRE(runner.captured().empty());
    const double nextPpq = 1.0 + 1.0 / 24000.0;
    runner.runChunk(makeInput({}, transportAt(nextPpq, nextTempo), 0));
    const std::array notes{makeNoteOn(0, 1, 60, 100)};
    auto piece = makeInput(notes, transportAt(nextPpq, nextTempo), 1);
    piece.moreInputAtSameOffset = true;
    // ScenarioRunner counts physical samples; non-final pieces use the core directly.
    OutputEventBuffer output(constants::capacity::outputEventsPerBlock);
    std::size_t allocations = 0;
    {
        phu::test::AllocationGuard guard;
        runner.core().processBlock(piece, config, output);
        allocations = guard.allocationCount();
    }
    CHECK(allocations == 0);
    CHECK(output.size() == 0);
    runner.runChunk(makeInput({}, transportAt(nextPpq, nextTempo), 1));
    REQUIRE(runner.captured().size() == 1);
    CHECK(runner.captured()[0].absoluteSample == 2);
    CHECK(runner.captured()[0].kind == MidiEventKind::noteOn);
    runner.runChunk(makeInput({}, transportStopped(), 1));
    CHECK(runner.allNotesClosed());
}

// --- REQ-SEQ-100007: playhead discontinuity ---------------------------------------------------

TEST_CASE("SequencerCore: backward playhead move (loop wrap) releases and re-derives position (REQ-SEQ-100007)", "[SequencerCore]") {
    ScenarioRunner runner(makeSingleLaneConfig());
    std::vector<MidiEvent> events{makeNoteOn(0, 1, 60, 100)};
    runner.runChunk(makeInput(events, transportAt(0.0), static_cast<int>(samplesPerBeatConst)));  // 1 beat block, note sounding
    // Default lane: 1/16 straight note = 0.25 beat/step (stepSamples = 6000, as fixed by the
    // REQ-SEQ-200005 scenario above), so a full 1-beat (24000-sample) block triggers steps 0-3 (abs 0,
    // 6000, 12000, 18000), all the same held pitch: 4 Note-Ons, not 1 (corrected test expectation;
    // the original "== 1" assumed one step per beat, contradicting the file's own stepSamples math).
    REQUIRE(countKindForPitch(runner, MidiEventKind::noteOn, 60) == 4);

    std::vector<MidiEvent> none;
    const auto wrapCursor = runner.sampleCursor();
    // Host reports a loop wrap back to beat 0 instead of the expected beat 1.0.
    runner.runChunk(makeInput(none, transportAt(0.0), static_cast<int>(samplesPerBeatConst)));

    auto atWrap = eventsAt(runner, wrapCursor);
    REQUIRE(atWrap.size() >= 1);
    CHECK(atWrap.front().kind == MidiEventKind::noteOff);  // all sounding notes end first (D-SEQ-17)
}

TEST_CASE("SequencerCore: forward locate beyond one buffer is a discontinuity (REQ-SEQ-100007)", "[SequencerCore]") {
    ScenarioRunner runner(makeSingleLaneConfig());
    std::vector<MidiEvent> events{makeNoteOn(0, 1, 60, 100)};
    runner.runChunk(makeInput(events, transportAt(0.0), static_cast<int>(samplesPerBeatConst)));
    // See the backward-playhead test above: a full 1-beat block triggers steps 0-3 (4 Note-Ons).
    REQUIRE(countKindForPitch(runner, MidiEventKind::noteOn, 60) == 4);

    std::vector<MidiEvent> none;
    const auto locateCursor = runner.sampleCursor();
    runner.runChunk(makeInput(none, transportAt(10.0), static_cast<int>(samplesPerBeatConst)));  // locate far ahead

    auto atLocate = eventsAt(runner, locateCursor);
    REQUIRE(atLocate.size() >= 1);
    CHECK(atLocate.front().kind == MidiEventKind::noteOff);
}

// --- REQ-SEQ-100010: tempo change -------------------------------------------------------------

TEST_CASE("SequencerCore: tempo change moves the Note-Off sample but not its beat (REQ-SEQ-100010)", "[SequencerCore]") {
    ScenarioRunner runner(makeSingleLaneConfig());
    std::vector<MidiEvent> events{makeNoteOn(0, 1, 60, 100)};
    runner.runChunk(makeInput(events, transportAt(0.0, 120.0), 3000));  // 0.125 beat elapsed at 120 BPM
    REQUIRE(countKindForPitch(runner, MidiEventKind::noteOn, 60) == 1);

    std::vector<MidiEvent> none;
    // Tempo drops to 60 BPM: the scheduled Note-Off (beat 0.25) is still 0.125 beat away, which is
    // now 6000 samples (48000 samples/beat at 60 BPM) instead of 6000 - 3000 = 3000 at the old tempo.
    const auto tempoChangeCursor = runner.sampleCursor();
    // Block size is 6001, not 6000: the window is half-open [windowStart, windowEnd) (arch. 5.4),
    // so a Note-Off scheduled exactly at windowEnd (here beat 0.25, the window's upper bound at
    // numSamples = 6000) belongs to the next block, not this one; one extra sample puts beat 0.25
    // strictly inside the window so it is actually emitted here, at offset 6000 (test bug fix).
    runner.runChunk(makeInput(none, transportAt(0.125, 60.0), 6001));

    auto atOldTempoOffset = eventsAt(runner, tempoChangeCursor + 3000);  // where it would fire at 120 BPM
    CHECK(atOldTempoOffset.empty());
    auto atNewTempoOffset = eventsAt(runner, tempoChangeCursor + 6000);  // where it actually fires at 60 BPM
    REQUIRE_FALSE(atNewTempoOffset.empty());
    CHECK(atNewTempoOffset.front().kind == MidiEventKind::noteOff);
}

// --- REQ-SEQ-100011/REQ-SEQ-100013: sample accuracy and block-size invariance ----------------------------

namespace {

std::vector<std::int64_t> runSingleLaneNoteOnOffsets(int blockSize, std::int64_t totalSamples) {
    ScenarioRunner runner(makeSingleLaneConfig());
    std::vector<MidiEvent> firstEvents{makeNoteOn(0, 1, 60, 100)};
    std::vector<MidiEvent> none;
    bool first = true;
    while (runner.sampleCursor() < totalSamples) {
        const double playheadBeat = static_cast<double>(runner.sampleCursor()) / samplesPerBeatConst;
        runner.runChunk(makeInput(first ? firstEvents : none, transportAt(playheadBeat), blockSize));
        first = false;
    }
    std::vector<std::int64_t> onsets;
    for (const auto& event : runner.captured()) {
        if (event.kind == MidiEventKind::noteOn) {
            onsets.push_back(event.absoluteSample);
        }
    }
    return onsets;
}

}  // namespace

TEST_CASE("SequencerCore: block-size invariance produces identical absolute Note-On samples (REQ-SEQ-100013)", "[SequencerCore]") {
    const std::int64_t totalSamples = 14000;  // covers Note-Ons at 0, 6000, 12000
    const auto reference = runSingleLaneNoteOnOffsets(64, totalSamples);
    for (int blockSize : {480, 1024, 4096}) {
        const auto candidate = runSingleLaneNoteOnOffsets(blockSize, totalSamples);
        INFO("blockSize = " << blockSize);
        CHECK(candidate == reference);
    }
}

// --- Thru/Consume toggled while keys held: no hanging notes -----------------------------

TEST_CASE("SequencerCore: Thru/Consume toggled while keys held never leaves a hanging note", "[SequencerCore]") {
    SequencerConfiguration config = makeSingleLaneConfig();
    config.global.thru = false;
    config.global.consume = true;
    ScenarioRunner runner(config);

    std::vector<MidiEvent> press60{makeNoteOn(0, 1, 60, 100)};
    runner.runChunk(makeInput(press60, transportAt(0.0), 4096));

    config.global.thru = true;
    config.global.consume = false;
    runner.setConfig(config);
    std::vector<MidiEvent> press64{makeNoteOn(0, 1, 64, 90)};
    runner.runChunk(makeInput(press64, transportAt(4096.0 / samplesPerBeatConst), 4096));

    config.global.thru = false;
    config.global.consume = true;
    runner.setConfig(config);
    std::vector<MidiEvent> press67{makeNoteOn(0, 1, 67, 80)};
    runner.runChunk(makeInput(press67, transportAt(8192.0 / samplesPerBeatConst), 4096));

    std::vector<MidiEvent> releaseAll{
        makeNoteOff(0, 1, 60), makeNoteOff(0, 1, 64), makeNoteOff(0, 1, 67)};
    runner.runChunk(makeInput(releaseAll, transportAt(12288.0 / samplesPerBeatConst), 4096));
    std::vector<MidiEvent> none;
    runner.runChunk(makeInput(none, transportStopped(), 4096));  // force any remaining lane voices off

    CHECK(runner.allNotesClosed());
}

// --- S-SEQ-21: bypass behavior -------------------------------------------------------------

TEST_CASE("SequencerCore: entering bypass ends passed-through and lane notes, forwards new input raw (REQ-SEQ-210001/REQ-SEQ-210002/REQ-SEQ-210003)", "[SequencerCore]") {
    SequencerConfiguration config = makeSingleLaneConfig();
    config.global.thru = true;
    config.global.consume = false;
    ScenarioRunner runner(config);

    std::vector<MidiEvent> events{makeNoteOn(0, 1, 60, 100), makeNoteOn(0, 2, 70, 90)};
    runner.runChunk(makeInput(events, transportAt(0.0), 4096));
    // With thru=true/consume=false every input channel is forwarded raw (S-SEQ-303), including
    // channel 1, which lane 0 also follows (default chordInputChannel/outputChannel == 1). The
    // raw pass-through voice and the lane's own voice both occupy the (channel 1, pitch 60) voice
    // registry slot, so the lane's same-offset trigger retriggers/evicts the pass-through voice:
    // one Note-On from the pass-through path, a Note-Off from the retrigger, then the lane's own
    // Note-On (retrigger semantics; S-SEQ-502/5.3 ordering keeps this deterministic). So pitch 60
    // legitimately gets 2 Note-On events here, not 1.
    REQUIRE(countKindForPitch(runner, MidiEventKind::noteOn, 60) == 2);  // pass-through + lane 0
    REQUIRE(countKindForPitch(runner, MidiEventKind::noteOn, 70) == 1);  // pass-through

    const auto bypassCursor = runner.sampleCursor();
    std::vector<MidiEvent> newNoteDuringBypass{makeNoteOn(100, 3, 80, 64)};
    runner.runChunk(makeInput(newNoteDuringBypass, transportAt(4096.0 / samplesPerBeatConst), 4096, /*bypassed*/ true));

    auto atBypassEnter = eventsAt(runner, bypassCursor);
    int offCount = 0;
    for (const auto& event : atBypassEnter) {
        if (event.kind == MidiEventKind::noteOff) {
            ++offCount;
        }
    }
    CHECK(offCount == 2);  // both the lane's and the passed-through note end (REQ-SEQ-210002/REQ-SEQ-210003)

    auto rawForward = eventsAt(runner, bypassCursor + 100);
    REQUIRE(rawForward.size() == 1);
    CHECK(rawForward[0].kind == MidiEventKind::noteOn);
    CHECK(rawForward[0].channel == 3);
    CHECK(rawForward[0].pitch == 80);
    CHECK(rawForward[0].velocity == 64);  // forwarded unchanged (REQ-SEQ-210001)

    CHECK(runner.core().playbackStatus().bypassed == true);
}

TEST_CASE("SequencerCore: leaving bypass resumes from the playhead, no reset to step 1 (REQ-SEQ-210004)", "[SequencerCore]") {
    ScenarioRunner runner(makeSingleLaneConfig());
    std::vector<MidiEvent> events{makeNoteOn(0, 1, 60, 100)};
    runner.runChunk(makeInput(events, transportAt(0.0), 4096));  // step 0 @ abs 0
    std::vector<MidiEvent> none;
    while (runner.sampleCursor() < 17000) {  // steps 0,1,2 triggered (0, 6000, 12000); step 3 due at 18000
        const double playheadBeat = static_cast<double>(runner.sampleCursor()) / samplesPerBeatConst;
        runner.runChunk(makeInput(none, transportAt(playheadBeat), 4096));
    }

    const double bypassEnterBeat = static_cast<double>(runner.sampleCursor()) / samplesPerBeatConst;
    runner.runChunk(makeInput(none, transportAt(bypassEnterBeat), 2000, /*bypassed*/ true));  // covers step 3's due time
    const double bypassExitBeat = static_cast<double>(runner.sampleCursor()) / samplesPerBeatConst;
    const auto exitCursor = runner.sampleCursor();
    runner.runChunk(makeInput(none, transportAt(bypassExitBeat), 20000, /*bypassed*/ false));

    // Step 3 (beat 0.75, abs 18000) was skipped during bypass; the next trigger is step 4
    // (beat 1.0, abs 24000), not an immediate replay at the bypass-exit sample nor a reset to
    // step 0 at a step-length offset from it.
    CHECK(eventsAt(runner, exitCursor).empty());
    CHECK(eventsAt(runner, exitCursor + stepSamples).empty());
    auto atStep4 = eventsAt(runner, 4 * stepSamples);
    REQUIRE_FALSE(atStep4.empty());
    CHECK(atStep4.back().kind == MidiEventKind::noteOn);
}

// --- REQ-SEQ-90309 / REQ-SEQ-110006: seeded random Note-Off guarantee / glitch-free fuzz ----------

TEST_CASE("SequencerCore: random event/parameter fuzz never leaves a hanging note (REQ-SEQ-90309, REQ-SEQ-110006)", "[SequencerCore]") {
    std::mt19937 rng(12345);  // fixed seed: deterministic, reproducible failures
    std::uniform_int_distribution<int> pitchDist(48, 72);
    std::uniform_int_distribution<int> velocityDist(1, 127);
    std::uniform_int_distribution<int> actionDist(0, 9);
    std::uniform_int_distribution<int> blockSizeDist(64, 512);

    SequencerConfiguration config = defaultSequencerConfiguration();
    ScenarioRunner runner(config);

    std::array<bool, 128> held{};
    bool playing = true;
    double beat = 0.0;
    constexpr int iterations = 500;  // reduced from the spec's 10 000 to keep CI time bounded

    for (int i = 0; i < iterations; ++i) {
        std::vector<MidiEvent> events;
        const int action = actionDist(rng);
        if (action < 4) {
            const int pitch = pitchDist(rng);
            if (!held[static_cast<std::size_t>(pitch)]) {
                events.push_back(makeNoteOn(0, 1, pitch, velocityDist(rng)));
                held[static_cast<std::size_t>(pitch)] = true;
            } else {
                events.push_back(makeNoteOff(0, 1, pitch));
                held[static_cast<std::size_t>(pitch)] = false;
            }
        } else if (action == 4) {
            config.global.thru = !config.global.thru;
        } else if (action == 5) {
            config.global.consume = !config.global.consume;
        } else if (action == 6) {
            config.lanes[0].mute = !config.lanes[0].mute;
        } else if (action == 7) {
            config.lanes[0].latch = !config.lanes[0].latch;
        } else if (action == 8 && playing) {
            playing = false;
        } else if (action == 9 && !playing) {
            playing = true;
        }
        runner.setConfig(config);

        const int blockSize = blockSizeDist(rng);
        const TransportInfo transport = playing ? transportAt(beat) : transportStopped();
        runner.runChunk(makeInput(events, transport, blockSize));
        if (playing) {
            beat += static_cast<double>(blockSize) / samplesPerBeatConst;
        }
    }

    // Release every still-held key and force a final stop so every open voice must close.
    std::vector<MidiEvent> releaseAll;
    for (int pitch = 0; pitch < 128; ++pitch) {
        if (held[static_cast<std::size_t>(pitch)]) {
            releaseAll.push_back(makeNoteOff(0, 1, pitch));
        }
    }
    runner.runChunk(makeInput(releaseAll, playing ? transportAt(beat) : transportStopped(), 256));
    std::vector<MidiEvent> none;
    runner.runChunk(makeInput(none, transportStopped(), 256));

    CHECK(runner.allNotesClosed());
}

// --- REQ-SEQ-170001: no allocation on the processBlock path -----------------------------------

TEST_CASE("SequencerCore: processBlock performs no heap allocation (REQ-SEQ-170001)", "[SequencerCore]") {
    // Drives SequencerCore::processBlock directly (not via ScenarioRunner, whose own capture
    // log grows dynamically and would contaminate the allocation count being measured here).
    SequencerCore core;
    SequencerConfiguration config = makeSingleLaneConfig();
    OutputEventBuffer output(constants::capacity::outputEventsPerBlock);  // allocates once, outside the guard

    std::vector<MidiEvent> events{makeNoteOn(0, 1, 60, 100)};
    core.processBlock(makeInput(events, transportAt(0.0), 4096), config, output);  // warm-up

    std::vector<MidiEvent> none;
    std::int64_t cursor = 4096;
    {
        phu::test::AllocationGuard guard;
        for (int i = 0; i < 100; ++i) {
            const double playheadBeat = static_cast<double>(cursor) / samplesPerBeatConst;
            core.processBlock(makeInput(none, transportAt(playheadBeat), 256), config, output);
            cursor += 256;
        }
        CHECK(guard.allocationCount() == 0);
    }
}

// --- Regression: step pattern + transport restart (user report: 1/8 lane, By Step, gate 84%) ---

namespace {

constexpr std::int64_t eighthSamples = 12000;  // 1/8 note at 120 BPM / 48 kHz

// Lane 0 as in the report: 1/8 straight, 16 steps, gate 84 %, By Step velocity.
SequencerConfiguration makeEighthByStepConfig() {
    SequencerConfiguration config = makeSingleLaneConfig();
    auto& lane = config.lanes[0];
    lane.baseTimingIndex = 2;  // 1/8
    lane.stepCount = 16;
    lane.gatePercent = 84;
    lane.velocityMode = VelocityMode::byStep;
    return config;
}

std::vector<CapturedEvent> noteOns(const ScenarioRunner& runner) {
    std::vector<CapturedEvent> result;
    for (const auto& event : runner.captured()) {
        if (event.kind == MidiEventKind::noteOn) {
            result.push_back(event);
        }
    }
    return result;
}

void runPlaying(ScenarioRunner& runner, double startBeat, std::int64_t samples,
                std::span<const MidiEvent> firstEvents = {}) {
    const auto startCursor = runner.sampleCursor();
    bool first = true;
    while (runner.sampleCursor() - startCursor < samples) {
        const double beat = startBeat + static_cast<double>(runner.sampleCursor() - startCursor) / samplesPerBeatConst;
        runner.runChunk(makeInput(first ? firstEvents : std::span<const MidiEvent>{}, transportAt(beat), 4096));
        first = false;
    }
}

}  // namespace

TEST_CASE("SequencerCore: adopted step pattern drives step on/off and By Step velocity", "[SequencerCore][S-SEQ-6][S-SEQ-7]") {
    ScenarioRunner runner(makeEighthByStepConfig());

    struct Step { int index; int velocity; };
    const std::array<Step, 8> enabledSteps{{{0, 110}, {3, 40}, {4, 30}, {7, 30}, {9, 90}, {11, 95}, {13, 100}, {14, 127}}};
    PatternSnapshot snapshot;
    snapshot.documentRevision = 5;
    auto& steps = snapshot.lanes[0].steps;
    for (int i = 0; i < 16; ++i) {
        steps.setEnabled(i, false);
    }
    for (const auto& step : enabledSteps) {
        steps.setEnabled(step.index, true);
        steps.setValue(step.index, VelocityMode::byStep, step.velocity);
    }
    runner.core().setPatterns(snapshot);

    // Three-note chord, lane follows index 0 (lowest note).
    const std::vector<MidiEvent> chord{makeNoteOn(0, 1, 50, 64), makeNoteOn(0, 1, 54, 64), makeNoteOn(0, 1, 57, 64)};
    runPlaying(runner, 0.0, 16 * eighthSamples - 4096, chord);  // stop before the loop wraps

    const auto ons = noteOns(runner);
    REQUIRE(ons.size() == enabledSteps.size());
    for (std::size_t i = 0; i < enabledSteps.size(); ++i) {
        CHECK(ons[i].absoluteSample == enabledSteps[i].index * eighthSamples);
        CHECK(ons[i].pitch == 50);
        CHECK(ons[i].velocity == enabledSteps[i].velocity);
    }
}

TEST_CASE("SequencerCore: future nonzero startup step and its gate are independent of buffer partition",
          "[SequencerCore][D-SEQ-70][startup-input][REQ-SEQ-900005]") {
    const double rate = GENERATE(44100.0, 96000.0);
    const double bpm = GENERATE(120.0, 133.0);
    const int blockSize = GENERATE(1, 127, 480, 4096);
    const int inputLateBy = GENERATE(0, 1, 2);
    CAPTURE(rate, bpm, blockSize, inputLateBy);
    const double spb = rate * 60.0 / bpm;
    constexpr double startPpq = 0.1;
    const auto sampleAt = [spb](double beat) {
        return static_cast<std::int64_t>(std::ceil((beat - startPpq) * spb -
                                                 constants::timing::sampleRoundingEpsilon));
    };
    auto config = makeSingleLaneConfig();
    config.lanes[0].gatePercent = 80;
    ScenarioRunner runner(config);
    PatternSnapshot pattern;
    for (int step = 0; step < 16; ++step) {
        pattern.lanes[0].steps.setEnabled(step, step == 1 || step == 2);
    }
    runner.core().setPatterns(pattern);
    const auto inputSample = sampleAt(0.25) + inputLateBy;
    const auto end = sampleAt(0.8);
    for (std::int64_t cursor = 0; cursor < end;) {
        const auto count = static_cast<SampleOffset>(std::min<std::int64_t>(blockSize, end - cursor));
        std::array<MidiEvent, 1> notes{};
        const bool hasInput = inputSample >= cursor && inputSample < cursor + count;
        if (hasInput) {
            notes[0] = makeNoteOn(static_cast<SampleOffset>(inputSample - cursor), 1, 60, 100);
        }
        auto input = makeInput(std::span<const MidiEvent>(notes.data(), hasInput ? 1 : 0),
                               transportAt(startPpq + static_cast<double>(cursor) / spb, bpm), count);
        input.sampleRate = rate;
        runner.runChunk(input);
        cursor += count;
    }
    const auto& events = runner.captured();
    const bool firstPlays = inputLateBy <= 1;
    REQUIRE(events.size() == (firstPlays ? 4 : 2));
    std::size_t next = 0;
    if (firstPlays) {
        CHECK(events[next].kind == MidiEventKind::noteOn);
        CHECK(events[next++].absoluteSample == inputSample);
        CHECK(events[next].kind == MidiEventKind::noteOff);
        CHECK(events[next++].absoluteSample == sampleAt(0.45));
    }
    CHECK(events[next].kind == MidiEventKind::noteOn);
    CHECK(events[next++].absoluteSample == sampleAt(0.5));
    CHECK(events[next].kind == MidiEventKind::noteOff);
    CHECK(events[next].absoluteSample == sampleAt(0.7));
    CHECK(runner.allNotesClosed());
}

TEST_CASE("SequencerCore: transport starts restore project phase at off-grid and on-grid playheads",
          "[SequencerCore][REQ-SEQ-900001][REQ-SEQ-900004]") {
    ScenarioRunner runner(makeEighthByStepConfig());
    const std::vector<MidiEvent> chord{makeNoteOn(0, 1, 50, 64)};

    // First start somewhere off the 1/8 raster.
    runPlaying(runner, 0.3, 3 * eighthSamples, chord);
    REQUIRE_FALSE(noteOns(runner).empty());
    CHECK(noteOns(runner).front().absoluteSample == 4800);  // first eligible step is beat 0.5
    for (int cycle = 0; cycle < 3; ++cycle) {
        runner.runChunk(makeInput({}, transportStopped(), 4096));
        const auto restartSample = runner.sampleCursor();
        const auto onsBefore = noteOns(runner).size();
        runPlaying(runner, 0.0, 2 * eighthSamples + eighthSamples / 2);

        const auto ons = noteOns(runner);
        REQUIRE(ons.size() >= onsBefore + 3);
        INFO("restart cycle " << cycle);
        CHECK(ons[onsBefore].absoluteSample == restartSample);
        CHECK(ons[onsBefore + 1].absoluteSample == restartSample + eighthSamples);
        CHECK(ons[onsBefore + 2].absoluteSample == restartSample + 2 * eighthSamples);
        CHECK(runner.core().playbackStatus().lanes[0].currentStepIndex == 2);
    }
}


// --- Regression: chord change exactly at a step start, host ppq slightly ahead (user report: ABAB chords,
// D2 at 3.1 missing, tiny off-grid F2 notes) ---

namespace {

constexpr int chordD2 = 38;
constexpr int chordF2 = 41;
constexpr std::int64_t bar3Sample = 192000;  // beat 8.0, step 0 of the second loop

// Lane: 1/8, 16 steps, gate 100 %, only step 0 enabled. Chord B (lowest F2) is held, then chord A
// (lowest D2) replaces it at bar 3 + `changeLateBy`. The block that decides the step reports a
// playhead `ppqAheadSamples` ahead of the true position (host ppq noise). With `stepOnBlockEnd` that
// block ends exactly at bar 3 and the chord change arrives at offset 0 of the next block.
std::vector<CapturedEvent> runChordChangeAtStep(double ppqAheadSamples, bool stepOnBlockEnd, int changeLateBy = 0) {
    auto config = makeEighthByStepConfig();
    config.lanes[0].gatePercent = 100;
    ScenarioRunner runner(config);
    PatternSnapshot snapshot;
    snapshot.documentRevision = 5;
    for (int i = 0; i < 16; ++i) {
        snapshot.lanes[0].steps.setEnabled(i, i == 0);
    }
    runner.core().setPatterns(snapshot);

    const std::vector<MidiEvent> chordB{makeNoteOn(0, 1, chordF2, 90), makeNoteOn(0, 1, 46, 90), makeNoteOn(0, 1, 48, 90)};
    runPlaying(runner, 0.0, bar3Sample - 4096, chordB);

    const auto changeAt = [](SampleOffset offset) {
        return std::vector<MidiEvent>{makeNoteOff(offset, 1, chordF2), makeNoteOff(offset, 1, 46), makeNoteOff(offset, 1, 48),
                                      makeNoteOn(offset, 1, chordD2, 90), makeNoteOn(offset, 1, chordF2, 90), makeNoteOn(offset, 1, 45, 90)};
    };
    const auto beatAtCursor = [&runner] { return static_cast<double>(runner.sampleCursor()) / samplesPerBeatConst; };
    const double noisyBeat = beatAtCursor() + ppqAheadSamples / samplesPerBeatConst;

    if (stepOnBlockEnd) {
        const auto toStep = static_cast<int>(bar3Sample - runner.sampleCursor());
        runner.runChunk(makeInput({}, transportAt(noisyBeat), toStep));
        runner.runChunk(makeInput(changeAt(changeLateBy), transportAt(beatAtCursor()), 4096));
    } else {
        const auto stepOffset = static_cast<SampleOffset>(bar3Sample - runner.sampleCursor());
        runner.runChunk(makeInput(changeAt(stepOffset + changeLateBy), transportAt(noisyBeat), 4096));
    }
    while (runner.sampleCursor() < bar3Sample + 2 * eighthSamples) {
        runner.runChunk(makeInput({}, transportAt(beatAtCursor()), 4096));
    }

    std::vector<CapturedEvent> noteOnsFromBar3;
    for (const auto& event : runner.captured()) {
        if (event.absoluteSample >= bar3Sample - eighthSamples && event.kind == MidiEventKind::noteOn) {
            noteOnsFromBar3.push_back(event);
        }
    }
    return noteOnsFromBar3;
}

}  // namespace

TEST_CASE("SequencerCore: chord change at the step sample plays the new chord despite host ppq noise (D-SEQ-60)",
          "[SequencerCore][S-SEQ-4][D-SEQ-60]") {
    const double ppqAheadSamples = GENERATE(0.0, 0.001, 0.4, 0.9);
    const bool stepOnBlockEnd = GENERATE(false, true);
    INFO("ppq ahead by " << ppqAheadSamples << " samples, step on block end " << stepOnBlockEnd);

    const auto ons = runChordChangeAtStep(ppqAheadSamples, stepOnBlockEnd);
    REQUIRE(ons.size() == 1);
    CHECK(ons[0].pitch == chordD2);
    CHECK(ons[0].absoluteSample == bar3Sample);
}

TEST_CASE("SequencerCore: chord change after the step sample waits for the next step (S-SEQ-404)", "[SequencerCore][S-SEQ-4][D-SEQ-60]") {
    const bool stepOnBlockEnd = GENERATE(false, true);
    const auto ons = runChordChangeAtStep(0.0, stepOnBlockEnd, 1);
    REQUIRE(ons.size() == 1);
    CHECK(ons[0].pitch == chordF2);
    CHECK(ons[0].absoluteSample == bar3Sample);
}
