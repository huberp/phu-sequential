#include <algorithm>
#include <array>
#include <catch2/catch_test_macros.hpp>
#include <map>
#include <numeric>
#include <string>

#include "sequencing/Constants.h"
#include "sequencing/NoteValues.h"
#include "sequencing/RandomGrid.h"

// M05 random grid generator (S-SEQ-240202, REQ-SEQ-240012..REQ-SEQ-240015, REQ-SEQ-240017; D-SEQ-66).
using namespace phu::sequencing;

namespace {

TickCount sumTicks(const TextGrid& grid) {
    TickCount total = 0;
    for (const auto& entry : grid.activeEntries()) {
        total += noteLengthTicks(entry);
    }
    return total;
}

RandomGridParameters withAllowed(TickCount target, int count, std::uint32_t seed,
                                 std::initializer_list<std::pair<int, Subdivision>> values) {
    RandomGridParameters parameters;
    parameters.targetTicks = target;
    parameters.entryCount = count;
    parameters.seed = seed;
    for (const auto& [denominator, subdivision] : values) {
        const auto& denominators = constants::timing::textGridDenominators;
        const auto index = static_cast<std::size_t>(std::find(denominators.begin(), denominators.end(), denominator) - denominators.begin());
        parameters.allowed.set(randomGridValueIndex(index, subdivision));
    }
    return parameters;
}

RandomGridParameters allValues(TickCount target, int count, std::uint32_t seed) {
    RandomGridParameters parameters;
    parameters.targetTicks = target;
    parameters.entryCount = count;
    parameters.seed = seed;
    parameters.allowed.set();
    return parameters;
}

constexpr TickCount whole = constants::timing::ticksPerWholeNote;

}  // namespace

TEST_CASE("RandomGrid: exact entry count and exact total length for all targets and counts", "[M05][REQ-SEQ-240012]") {
    const std::array<TickCount, 5> targets{whole * 4, whole * 2, whole, whole / 2 * 3, whole / 64 * 2 / 3};
    for (const auto target : targets) {
        for (const int count : {1, 2, 5, 12, 33, 64}) {
            for (std::uint32_t seed = 0; seed < 8; ++seed) {
                const auto parameters = allValues(target, count, seed);
                if (checkRandomGrid(parameters) != RandomGridFailure::none) {
                    CHECK_FALSE(generateRandomGrid(parameters).has_value());
                    continue;
                }
                const auto grid = generateRandomGrid(parameters);
                REQUIRE(grid.has_value());
                CHECK(grid->entryCount == count);
                CHECK(sumTicks(*grid) == target);
            }
        }
    }
}

TEST_CASE("RandomGrid: twelve entries fill 1/1 with mixed straight, triplet and dotted values", "[M05][REQ-SEQ-240012]") {
    const auto grid = generateRandomGrid(allValues(whole, 12, 42));
    REQUIRE(grid.has_value());
    CHECK(grid->entryCount == 12);
    CHECK(sumTicks(*grid) == whole);
}

TEST_CASE("RandomGrid: only allowed values appear and repeats are allowed", "[M05][REQ-SEQ-240014]") {
    const auto single = withAllowed(whole, 4, 1, {{4, Subdivision::straight}});
    const auto grid = generateRandomGrid(single);
    REQUIRE(grid.has_value());
    const bool onlyQuarters = std::all_of(grid->activeEntries().begin(), grid->activeEntries().end(),
                                          [](const NoteLength& length) { return length == NoteLength{4, Subdivision::straight}; });
    CHECK(onlyQuarters);

    const auto mixed = withAllowed(whole, 6, 7, {{8, Subdivision::triplet}, {4, Subdivision::dotted}, {8, Subdivision::straight}});
    for (std::uint32_t seed = 0; seed < 20; ++seed) {
        auto parameters = mixed;
        parameters.seed = seed;
        const auto result = generateRandomGrid(parameters);
        REQUIRE(result.has_value());
        for (const auto& entry : result->activeEntries()) {
            const bool allowed = entry == NoteLength{8, Subdivision::triplet} || entry == NoteLength{4, Subdivision::dotted} ||
                                 entry == NoteLength{8, Subdivision::straight};
            CHECK(allowed);
        }
    }
}

TEST_CASE("RandomGrid: same parameters and seed give the same grid, different seeds differ", "[M05][REQ-SEQ-240015]") {
    const auto a = generateRandomGrid(allValues(whole, 12, 5));
    const auto b = generateRandomGrid(allValues(whole, 12, 5));
    REQUIRE(a.has_value());
    REQUIRE(b.has_value());
    CHECK(*a == *b);
    bool anyDifferent = false;
    for (std::uint32_t seed = 6; seed < 16; ++seed) {
        anyDifferent = anyDifferent || !(*a == *generateRandomGrid(allValues(whole, 12, seed)));
    }
    CHECK(anyDifferent);
}

TEST_CASE("RandomGrid: every valid grid is equally likely", "[M05][REQ-SEQ-240015]") {
    // 3 entries of 1/4, 1/8 and 1/16 summing to 1/2: exactly the three orders of (1/4, 1/8, 1/8).
    auto parameters = withAllowed(whole / 2, 3, 0, {{4, Subdivision::straight}, {8, Subdivision::straight}, {16, Subdivision::straight}});
    std::map<std::string, int> frequency;
    constexpr int draws = 3000;
    for (std::uint32_t seed = 0; seed < draws; ++seed) {
        parameters.seed = seed;
        frequency[formatTextGrid(*generateRandomGrid(parameters))]++;
    }
    REQUIRE(frequency.size() == 3);
    for (const auto& [grid, count] : frequency) {
        INFO(grid);
        CHECK(count > 850);
        CHECK(count < 1150);
    }
}

TEST_CASE("RandomGrid: unsolvable requests report the reason and generate nothing", "[M05][REQ-SEQ-240017]") {
    CHECK(checkRandomGrid(allValues(whole, 0, 1)) == RandomGridFailure::entryCountOutOfRange);
    CHECK(checkRandomGrid(allValues(whole, 65, 1)) == RandomGridFailure::entryCountOutOfRange);

    RandomGridParameters none;
    none.entryCount = 4;
    CHECK(checkRandomGrid(none) == RandomGridFailure::noAllowedValue);
    CHECK_FALSE(generateRandomGrid(none).has_value());

    const auto tooShort = withAllowed(whole, 64, 1, {{2, Subdivision::straight}, {4, Subdivision::straight}});
    CHECK(checkRandomGrid(tooShort) == RandomGridFailure::lengthNotReachable);  // 64 entries of at least 1/4 exceed 1/1
    CHECK_FALSE(generateRandomGrid(tooShort).has_value());

    const auto notDivisible = withAllowed(whole, 3, 1, {{4, Subdivision::straight}});
    CHECK(checkRandomGrid(notDivisible) == RandomGridFailure::lengthNotReachable);  // 3 x 1/4 != 1/1

    CHECK(checkRandomGrid(withAllowed(0, 3, 1, {{4, Subdivision::straight}})) == RandomGridFailure::lengthNotReachable);
}

TEST_CASE("RandomGrid: largest request (4/1, 64 entries, all values) is generated", "[M05][REQ-SEQ-240012]") {
    const auto grid = generateRandomGrid(allValues(whole * 4, 64, 99));
    REQUIRE(grid.has_value());
    CHECK(grid->entryCount == 64);
    CHECK(sumTicks(*grid) == whole * 4);
}
