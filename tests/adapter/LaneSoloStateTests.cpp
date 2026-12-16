#include <catch2/catch_test_macros.hpp>

#include "LaneSoloState.h"

using phu::plugin::LaneSoloState;

TEST_CASE("Lane solo: regular clicks toggle membership and allow multiple lanes",
          "[M19][REQ-SEQ-40701]") {
    LaneSoloState state;

    CHECK(state.mask() == 0);
    state.click(1, false);
    CHECK(state.mask() == (1u << 1));
    CHECK_FALSE(LaneSoloState::mutesLane(state.mask(), 1));
    CHECK(LaneSoloState::mutesLane(state.mask(), 0));

    state.click(4, false);
    CHECK(state.mask() == ((1u << 1) | (1u << 4)));
    state.click(1, false);
    CHECK(state.mask() == (1u << 4));
    state.click(4, false);
    CHECK(state.mask() == 0);
}

TEST_CASE("Lane solo: Shift-click isolates a lane and keeps it soloed",
          "[M19][REQ-SEQ-40702]") {
    LaneSoloState state;
    state.click(0, false);
    state.click(5, false);

    state.click(3, true);
    CHECK(state.mask() == (1u << 3));
    CHECK(LaneSoloState::mutesLane(state.mask(), 5));

    state.click(3, true);
    CHECK(state.mask() == (1u << 3));
}

TEST_CASE("Lane solo: invalid lane clicks do not alter the solo set",
          "[M19][REQ-SEQ-40701]") {
    LaneSoloState state;
    state.click(2, false);

    state.click(-1, false);
    state.click(phu::sequencing::constants::lanes::laneCount, true);
    CHECK(state.mask() == (1u << 2));
}
