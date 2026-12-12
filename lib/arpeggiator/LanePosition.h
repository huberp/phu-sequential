#pragma once

#include "sequencing/MusicalTime.h"
#include "sequencing/StepTiming.h"
#include <cstdint>

namespace phu::arpeggiator {

/// Containing grid interval and proximity to its start (spec 10.1).
struct LanePosition {
    std::int64_t loopIndex = 0;
    int stepIndex = 0;
    bool isAtStepStart = false;
};

/// [RT] Locate the containing grid interval without rounding to a future boundary (spec 10.1).
[[nodiscard]] LanePosition derivePosition(
    sequencing::Beats playheadBeat,
    sequencing::Beats phaseOffsetBeat,
    const sequencing::GridLayout& layout) noexcept;

[[nodiscard]] sequencing::Beats stepStartBeat(
    sequencing::Beats phaseOffsetBeat,
    std::int64_t loopIndex,
    int stepIndex,
    const sequencing::GridLayout& layout) noexcept;

[[nodiscard]] sequencing::Beats reanchorPhaseOffset(
    sequencing::Beats commitBeat,
    int newStepIndex,
    const sequencing::GridLayout& newLayout) noexcept;

} // namespace phu::arpeggiator
