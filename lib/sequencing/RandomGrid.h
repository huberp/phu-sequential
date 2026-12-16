#pragma once

#include "sequencing/MusicalTime.h"
#include "sequencing/NoteValues.h"
#include "sequencing/TextGridParser.h"

#include <bitset>
#include <cstddef>
#include <cstdint>
#include <optional>

// Random text grid of a given total length (S-SEQ-240202, REQ-SEQ-240012..REQ-SEQ-240015; D-SEQ-66). Pure and JUCE-free; message thread only.
namespace phu::sequencing {

inline constexpr std::size_t randomGridDenominatorCount = constants::timing::textGridDenominators.size();

// Position of the (denominator, subdivision) value in `RandomGridParameters::allowed`.
[[nodiscard]] constexpr std::size_t randomGridValueIndex(std::size_t denominatorIndex, Subdivision subdivision) noexcept {
    return denominatorIndex * subdivisionCount + static_cast<std::size_t>(subdivision);
}

struct RandomGridParameters {
    TickCount targetTicks = constants::timing::ticksPerWholeNote;  // exact integer ticks (D-SEQ-3); default 1/1
    int entryCount = 8;                                            // 1..textGridMaximumEntries
    std::bitset<randomGridDenominatorCount * subdivisionCount> allowed;  // see randomGridValueIndex
    std::uint32_t seed = 0;
};

enum class RandomGridFailure : std::uint8_t { none, entryCountOutOfRange, noAllowedValue, lengthNotReachable };

// Cheap feasibility check (REQ-SEQ-240017) for live UI feedback.
[[nodiscard]] RandomGridFailure checkRandomGrid(const RandomGridParameters&);

// A grid with exactly `entryCount` entries summing to exactly `targetTicks`, drawn with equal probability from all
// ordered grids over the allowed values. Same parameters give the same grid on every platform (REQ-SEQ-240015).
// Returns nullopt iff checkRandomGrid() != none.
[[nodiscard]] std::optional<TextGrid> generateRandomGrid(const RandomGridParameters&);

}  // namespace phu::sequencing
