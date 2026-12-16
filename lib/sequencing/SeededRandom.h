#pragma once

#include <cstdint>

namespace phu::sequencing {

// splitmix64: a fixed algorithm so a seed yields the same sequence on every platform (S-SEQ-2405, D-SEQ-66).
// Core code never uses std::rand or std::random_device.
struct SeededRandom {
    std::uint64_t state;

    // Next 32 random bits.
    std::uint32_t next() noexcept { return static_cast<std::uint32_t>(next64() >> 32); }

    // Next 64 random bits.
    std::uint64_t next64() noexcept {
        state += 0x9E3779B97F4A7C15ULL;
        auto z = state;
        z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
        z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
        return z ^ (z >> 31);
    }
};

}  // namespace phu::sequencing
