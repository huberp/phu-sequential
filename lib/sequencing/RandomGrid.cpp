#include "sequencing/RandomGrid.h"

#include "sequencing/SeededRandom.h"

#include <algorithm>
#include <array>
#include <numeric>
#include <vector>

namespace phu::sequencing {

namespace {

// Largest possible number of grids: 21 values ^ 64 entries < 2^282.
constexpr std::size_t bigCountWords = 5;

// Fixed-width unsigned integer (320 bit, little endian words) for exact counting of grids (D-SEQ-66).
struct BigCount {
    std::array<std::uint64_t, bigCountWords> words{};

    [[nodiscard]] bool isZero() const noexcept {
        return std::all_of(words.begin(), words.end(), [](std::uint64_t w) { return w == 0; });
    }
    [[nodiscard]] static BigCount one() noexcept {
        BigCount value;
        value.words[0] = 1;
        return value;
    }
    BigCount& operator+=(const BigCount& other) noexcept {
        std::uint64_t carry = 0;
        for (std::size_t i = 0; i < bigCountWords; ++i) {
            const auto sum = words[i] + other.words[i];
            const auto sumWithCarry = sum + carry;
            carry = (sum < words[i] ? 1U : 0U) + (sumWithCarry < sum ? 1U : 0U);
            words[i] = sumWithCarry;
        }
        return *this;
    }
    // Requires *this >= other.
    BigCount& operator-=(const BigCount& other) noexcept {
        std::uint64_t borrow = 0;
        for (std::size_t i = 0; i < bigCountWords; ++i) {
            const auto difference = words[i] - other.words[i];
            const auto differenceWithBorrow = difference - borrow;
            borrow = (words[i] < other.words[i] ? 1U : 0U) + (difference < borrow ? 1U : 0U);
            words[i] = differenceWithBorrow;
        }
        return *this;
    }
    [[nodiscard]] friend bool operator<(const BigCount& a, const BigCount& b) noexcept {
        for (std::size_t i = bigCountWords; i-- > 0;) {
            if (a.words[i] != b.words[i]) {
                return a.words[i] < b.words[i];
            }
        }
        return false;
    }
    [[nodiscard]] int bitLength() const noexcept {
        for (std::size_t i = bigCountWords; i-- > 0;) {
            if (words[i] != 0) {
                int bits = 0;
                for (auto w = words[i]; w != 0; w >>= 1) {
                    ++bits;
                }
                return static_cast<int>(i) * 64 + bits;
            }
        }
        return 0;
    }
};

// Uniform value in [0, bound) by rejection sampling on whole random words. Requires bound > 0.
BigCount randomBelow(const BigCount& bound, SeededRandom& random) noexcept {
    const int bits = bound.bitLength();
    for (;;) {
        BigCount candidate;
        for (std::size_t i = 0; i < bigCountWords; ++i) {
            const int low = static_cast<int>(i) * 64;
            if (low >= bits) {
                break;
            }
            auto word = random.next64();
            if (bits - low < 64) {
                word &= (std::uint64_t{1} << (bits - low)) - 1U;
            }
            candidate.words[i] = word;
        }
        if (candidate < bound) {
            return candidate;
        }
    }
}

struct Candidate {
    NoteLength length;
    int units;  // ticks / unit
};

struct Problem {
    RandomGridFailure failure = RandomGridFailure::none;
    std::vector<Candidate> candidates;
    int targetUnits = 0;
};

// Candidate values in the fixed order of the registry (denominator ascending, then straight, triplet, dotted); all
// lengths and the target are divided by their greatest common divisor.
Problem describe(const RandomGridParameters& parameters) {
    Problem problem;
    if (parameters.entryCount < 1 || parameters.entryCount > constants::timing::textGridMaximumEntries) {
        problem.failure = RandomGridFailure::entryCountOutOfRange;
        return problem;
    }
    std::vector<std::pair<NoteLength, TickCount>> values;
    for (std::size_t d = 0; d < randomGridDenominatorCount; ++d) {
        for (int s = 0; s < subdivisionCount; ++s) {
            const auto subdivision = static_cast<Subdivision>(s);
            if (parameters.allowed.test(randomGridValueIndex(d, subdivision))) {
                const NoteLength length{constants::timing::textGridDenominators[d], subdivision};
                values.emplace_back(length, noteLengthTicks(length));
            }
        }
    }
    if (values.empty()) {
        problem.failure = RandomGridFailure::noAllowedValue;
        return problem;
    }
    TickCount unit = 0;
    for (const auto& value : values) {
        unit = std::gcd(unit, value.second);
    }
    if (parameters.targetTicks <= 0 || parameters.targetTicks % unit != 0) {
        problem.failure = RandomGridFailure::lengthNotReachable;
        return problem;
    }
    problem.targetUnits = static_cast<int>(parameters.targetTicks / unit);
    for (const auto& value : values) {
        problem.candidates.push_back({value.first, static_cast<int>(value.second / unit)});
    }
    return problem;
}

// reachable[n][r]: n entries can sum to r units.
std::vector<std::vector<std::uint8_t>> reachability(const Problem& problem, int entryCount) {
    const auto width = static_cast<std::size_t>(problem.targetUnits) + 1;
    std::vector<std::vector<std::uint8_t>> reachable(static_cast<std::size_t>(entryCount) + 1,
                                                     std::vector<std::uint8_t>(width, 0));
    reachable[0][0] = 1;
    for (int n = 1; n <= entryCount; ++n) {
        const auto& previous = reachable[static_cast<std::size_t>(n) - 1];
        auto& current = reachable[static_cast<std::size_t>(n)];
        for (const auto& candidate : problem.candidates) {
            for (std::size_t r = static_cast<std::size_t>(candidate.units); r < width; ++r) {
                if (previous[r - static_cast<std::size_t>(candidate.units)] != 0) {
                    current[r] = 1;
                }
            }
        }
    }
    return reachable;
}

}  // namespace

RandomGridFailure checkRandomGrid(const RandomGridParameters& parameters) {
    const auto problem = describe(parameters);
    if (problem.failure != RandomGridFailure::none) {
        return problem.failure;
    }
    const auto reachable = reachability(problem, parameters.entryCount);
    return reachable[static_cast<std::size_t>(parameters.entryCount)][static_cast<std::size_t>(problem.targetUnits)] != 0
               ? RandomGridFailure::none
               : RandomGridFailure::lengthNotReachable;
}

std::optional<TextGrid> generateRandomGrid(const RandomGridParameters& parameters) {
    if (checkRandomGrid(parameters) != RandomGridFailure::none) {
        return std::nullopt;
    }
    const auto problem = describe(parameters);
    const auto width = static_cast<std::size_t>(problem.targetUnits) + 1;
    const auto entryCount = static_cast<std::size_t>(parameters.entryCount);

    // count[n * width + r]: number of ordered sequences of n candidates with total r units.
    std::vector<BigCount> count((entryCount + 1) * width);
    count[0] = BigCount::one();
    for (std::size_t n = 1; n <= entryCount; ++n) {
        for (std::size_t r = 0; r < width; ++r) {
            BigCount sum;
            for (const auto& candidate : problem.candidates) {
                const auto units = static_cast<std::size_t>(candidate.units);
                if (r >= units) {
                    sum += count[(n - 1) * width + (r - units)];
                }
            }
            count[n * width + r] = sum;
        }
    }

    SeededRandom random{parameters.seed};
    TextGrid grid;
    grid.entryCount = parameters.entryCount;
    std::size_t remaining = static_cast<std::size_t>(problem.targetUnits);
    for (std::size_t n = entryCount; n >= 1; --n) {
        auto pick = randomBelow(count[n * width + remaining], random);
        for (const auto& candidate : problem.candidates) {
            const auto units = static_cast<std::size_t>(candidate.units);
            if (remaining < units) {
                continue;
            }
            const auto& ways = count[(n - 1) * width + (remaining - units)];
            if (pick < ways) {
                grid.entries[entryCount - n] = candidate.length;
                remaining -= units;
                break;
            }
            pick -= ways;
        }
    }
    return grid;
}

}  // namespace phu::sequencing
