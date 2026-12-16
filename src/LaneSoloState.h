#pragma once

#include "sequencing/Constants.h"

#include <atomic>
#include <cstdint>

namespace phu::plugin {

// Holds the transient, per-instance solo set described in spec S-SEQ-407.
class LaneSoloState final {
public:
    using Mask = std::uint32_t;

    // Returns a snapshot of the lanes currently soloed.
    [[nodiscard]] Mask mask() const noexcept
    {
        return mask_.load(std::memory_order_relaxed);
    }

    // Toggles a lane, or replaces the set when soloOnly is true.
    void click(int laneIndex, bool soloOnly) noexcept
    {
        if (laneIndex < 0 || laneIndex >= sequencing::constants::lanes::laneCount) {
            return;
        }

        auto current = mask_.load(std::memory_order_relaxed);
        Mask next = 0;
        do {
            next = nextMask(current, laneIndex, soloOnly);
        } while (!mask_.compare_exchange_weak(current, next, std::memory_order_relaxed,
                                               std::memory_order_relaxed));
    }

    // Computes click's state transition without modifying shared state.
    [[nodiscard]] static constexpr Mask nextMask(Mask current, int laneIndex, bool soloOnly) noexcept
    {
        if (laneIndex < 0 || laneIndex >= sequencing::constants::lanes::laneCount) {
            return current;
        }

        const auto laneBit = Mask{1} << laneIndex;
        if (soloOnly) {
            return laneBit;
        }
        return (current & laneBit) != 0 ? current & ~laneBit : current | laneBit;
    }

    // Returns whether the lane's bit is set in the solo mask.
    [[nodiscard]] static constexpr bool isSoloed(Mask mask, int laneIndex) noexcept
    {
        return laneIndex >= 0 && laneIndex < sequencing::constants::lanes::laneCount
            && (mask & (Mask{1} << laneIndex)) != 0;
    }

    // Returns whether an active solo set suppresses the lane.
    [[nodiscard]] static constexpr bool mutesLane(Mask mask, int laneIndex) noexcept
    {
        return mask != 0 && !isSoloed(mask, laneIndex);
    }

private:
    std::atomic<Mask> mask_{0};
};

}  // namespace phu::plugin
