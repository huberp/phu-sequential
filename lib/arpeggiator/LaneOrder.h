#pragma once

#include "sequencing/Command.h"
#include "sequencing/Constants.h"

#include <array>

namespace phu::arpeggiator {

// Lane display order (S-SEQ-408, D-SEQ-65): lane indices (0-based) by display position. Global plugin state, not part
// of any LaneState; the audio thread never reads it. Pure value type.
struct LaneOrder {
    std::array<int, sequencing::constants::lanes::laneCount> positions = identityPositions();

    [[nodiscard]] static constexpr std::array<int, sequencing::constants::lanes::laneCount> identityPositions() noexcept {
        std::array<int, sequencing::constants::lanes::laneCount> result{};
        for (int i = 0; i < sequencing::constants::lanes::laneCount; ++i) {
            result[static_cast<std::size_t>(i)] = i;
        }
        return result;
    }

    // True when positions is a permutation of 0..laneCount-1.
    [[nodiscard]] bool isValid() const noexcept;
    // This order when valid, otherwise the ascending order (S-SEQ-13).
    [[nodiscard]] LaneOrder sanitized() const noexcept;
    [[nodiscard]] int laneAt(int position) const noexcept { return positions[static_cast<std::size_t>(position)]; }
    // Display position of a lane; laneCount when the lane is not present.
    [[nodiscard]] int positionOf(int laneIndex) const noexcept;
    // Moves the lane at `from` to `to`; the lanes in between shift by one. Out-of-range positions: unchanged.
    [[nodiscard]] LaneOrder moved(int from, int to) const noexcept;

    friend bool operator==(const LaneOrder&, const LaneOrder&) noexcept = default;
};

// Implemented by the adapter (D-SEQ-65); keeps MoveLaneCommand JUCE-free. [MT]
class LaneOrderAccess {
public:
    virtual ~LaneOrderAccess() = default;
    [[nodiscard]] virtual LaneOrder get() const = 0;
    virtual void set(const LaneOrder&) = 0;
};

// Undoable move of a lane to another display position (S-SEQ-240206). Not a LaneCommand: no LaneState changes.
class MoveLaneCommand final : public sequencing::Command {
public:
    MoveLaneCommand(LaneOrderAccess& access, int fromPosition, int toPosition) noexcept
        : access_(access), from_(fromPosition), to_(toPosition) {}

    void execute() override;
    void undo() override;
    [[nodiscard]] std::string getName() const override { return "Move Lane"; }

private:
    LaneOrderAccess& access_;
    int from_;
    int to_;
    LaneOrder saved_;
};

}  // namespace phu::arpeggiator
