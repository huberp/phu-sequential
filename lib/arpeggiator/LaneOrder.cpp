#include "arpeggiator/LaneOrder.h"

#include <algorithm>
#include <cstddef>

namespace phu::arpeggiator {

using sequencing::constants::lanes::laneCount;

bool LaneOrder::isValid() const noexcept {
    std::array<bool, laneCount> seen{};
    for (const int lane : positions) {
        if (lane < 0 || lane >= laneCount || seen[static_cast<std::size_t>(lane)]) {
            return false;
        }
        seen[static_cast<std::size_t>(lane)] = true;
    }
    return true;
}

LaneOrder LaneOrder::sanitized() const noexcept {
    return isValid() ? *this : LaneOrder{};
}

int LaneOrder::positionOf(int laneIndex) const noexcept {
    const auto it = std::find(positions.begin(), positions.end(), laneIndex);
    return static_cast<int>(it - positions.begin());
}

LaneOrder LaneOrder::moved(int from, int to) const noexcept {
    if (from < 0 || from >= laneCount || to < 0 || to >= laneCount || from == to) {
        return *this;
    }
    LaneOrder result = *this;
    const auto first = result.positions.begin();
    if (from < to) {
        std::rotate(first + from, first + from + 1, first + to + 1);
    } else {
        std::rotate(first + to, first + from, first + from + 1);
    }
    return result;
}

void MoveLaneCommand::execute() {
    saved_ = access_.get();
    access_.set(saved_.moved(from_, to_));
}

void MoveLaneCommand::undo() {
    access_.set(saved_);
}

}  // namespace phu::arpeggiator
