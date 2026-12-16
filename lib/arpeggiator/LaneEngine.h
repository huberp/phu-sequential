#pragma once

#include "LaneConfiguration.h"
#include "BlockClock.h"
#include "LanePosition.h"
#include "sequencing/MusicalTime.h"
#include "sequencing/VoiceRegistry.h"
#include "sequencing/OutputEventBuffer.h"
#include "sequencing/HeldNoteTracker.h"
#include "sequencing/Constants.h"
#include <optional>
#include <array>
#include <bitset>
#include <cstdint>

namespace phu::arpeggiator {

struct LaneContext {
    sequencing::VoiceRegistry& voices;
    sequencing::OutputEventBuffer& output;
    const sequencing::HeldNoteTracker& heldNotes;
    const BlockClock& clock;
    int chordInputChannel;
};

struct LaneStatus {
    int currentStepIndex = -1;
    int activeStepCount = 0;
    bool isRunning = false;
    bool hasLatchedNote = false;
};

class LaneEngine {
public:
    explicit LaneEngine(sequencing::OwnerId owner) noexcept;
    void reset() noexcept;

    void updateSettings(
        const LaneParameters& params,
        const LanePattern& pattern,
        LaneContext& context) noexcept;

    [[nodiscard]] bool resynchronizeRequested() const noexcept;

    // [RT] Initialize project-referenced phase without enabling scheduling (spec 10.1).
    void anchorTransportStart(sequencing::Beats playheadBeat) noexcept;
    // [RT] Select the first eligible effective start on the project grid (spec 10.1).
    void startTransport(sequencing::Beats playheadBeat) noexcept;
    void stop(LaneContext& context) noexcept;
    // [RT] Re-select from the playhead while retaining the lane's phase (spec 10.4).
    void resynchronize(
        sequencing::Beats playheadBeat,
        sequencing::SampleOffset offset,
        bool releaseVoices,
        LaneContext& context) noexcept;

    // Restart (spec 4.9, D-SEQ-68): a restart is a second timeline event; it re-anchors step 0 at its boundary.
    void onHeldNotesChanged(sequencing::SampleOffset offset, LaneContext& context) noexcept;

    [[nodiscard]] sequencing::Beats nextTimelineBeat() const noexcept;
    void processNextTimelineEvent(LaneContext& context) noexcept;
    [[nodiscard]] LaneStatus status() const noexcept;

    void onPatternAdopted(const LanePattern& pattern, std::uint64_t documentRevision) noexcept;
    [[nodiscard]] std::uint32_t discardRevision() const noexcept;
    [[nodiscard]] const std::array<std::uint64_t, sequencing::constants::lanes::maximumStepCount>&
    discardMask() const noexcept;

private:
    /// Audio-thread-owned input rendezvous lifecycle (spec 10.3; design 4.3 item 7).
    class InputRendezvous {
    public:
        /// Discard the candidate's rendezvous.
        void clear() noexcept { arm(false); }

        /// Enable the source check for a newly selected candidate.
        void arm(bool enabled) noexcept {
            state_ = enabled ? State::armed : State::inactive;
            originalBeat_ = 0;
        }

        /// Retain the musical start while deferring the onset by one sample.
        void defer(sequencing::Beats originalBeat, bool toNextBlock) noexcept {
            originalBeat_ = originalBeat;
            state_ = toNextBlock ? State::deferredToNextBlock : State::deferred;
        }

        /// Consume the cross-call marker; the caller maps the onset with the new clock.
        [[nodiscard]] bool resumeAtBlockStart() noexcept {
            if (state_ != State::deferredToNextBlock) {
                return false;
            }
            state_ = State::deferred;
            return true;
        }

        /// Whether the candidate still needs its source check.
        [[nodiscard]] bool isArmed() const noexcept { return state_ == State::armed; }
        /// Whether a source check or deferred onset remains outstanding.
        [[nodiscard]] bool isActive() const noexcept { return state_ != State::inactive; }
        /// Whether the candidate's onset was deferred.
        [[nodiscard]] bool isDeferred() const noexcept {
            return state_ == State::deferred || state_ == State::deferredToNextBlock;
        }

        /// Preserve the original gate reference for a deferred onset.
        [[nodiscard]] sequencing::Beats musicalBeat(sequencing::Beats scheduledBeat) const noexcept {
            return isDeferred() ? originalBeat_ : scheduledBeat;
        }

    private:
        enum class State { inactive, armed, deferred, deferredToNextBlock };
        State state_ = State::inactive;
        sequencing::Beats originalBeat_ = 0;
    };

    // Implementation-detail helpers (not part of the architecture.md sketch).
    [[nodiscard]] sequencing::SourceSelector effectiveCommittedSelector(const LaneContext& context) const noexcept;
    void commitPendingSelector() noexcept;
    void commitPendingLayoutWithoutReanchor() noexcept;
    void recordDiscardIfDecrease(const sequencing::GridLayout& oldLayout,
                                  const sequencing::GridLayout& newLayout) noexcept;
    void triggerStep(int stepIndex, sequencing::Beats triggerBeat, sequencing::SampleOffset offset,
                     LaneContext& context) noexcept;
    void scheduleNextStepStart(int stepIndex, std::int64_t loopIndex) noexcept;
    void selectNextStepStart(sequencing::Beats playheadBeat) noexcept;
    void clearPendingRestart() noexcept;
    void detectRestartTrigger(const std::optional<sequencing::SourceNote>& previous,
                              const std::optional<sequencing::SourceNote>& current,
                              bool pitchSetChanged, sequencing::SampleOffset offset,
                              const LaneContext& context) noexcept;


    sequencing::OwnerId owner_;
    const LanePattern* pattern_ = nullptr;
    std::uint64_t currentDocumentRevision_ = 0;
    std::uint32_t discardRevision_ = 0;
    std::array<std::uint64_t, sequencing::constants::lanes::maximumStepCount> discardedAtRevision_{};
    LaneParameters requested_{};
    sequencing::SourceSelector committedSelector_{};
    sequencing::GridLayout committedLayout_{};
    sequencing::GridLayout requestedLayout_{};
    bool selectorPending_ = false;
    bool layoutPending_ = false;
    bool resynchronizeRequested_ = false;
    bool running_ = false;
    InputRendezvous rendezvous_;
    sequencing::Beats phaseOffsetBeat_ = 0;
    struct NextStepStart {
        sequencing::Beats effectiveBeat;
        std::int64_t loopIndex;
        int stepIndex;
    };
    NextStepStart nextStepStart_{};
    int currentStepIndex_ = -1;
    std::optional<sequencing::SourceNote> lastObservedSource_;
    std::bitset<sequencing::constants::midi::pitchCount> lastObservedPitches_;  // RestartMode::chordChange (D-SEQ-68)
    bool restartAtNextStep_ = false;                  // pending restart, RestartQuantize::nextStep
    std::optional<sequencing::Beats> restartImmediateBeat_;  // pending restart, RestartQuantize::immediate
    std::optional<sequencing::SourceNote> latchMemory_;
};

} // namespace phu::arpeggiator
