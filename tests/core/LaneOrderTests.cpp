#include <catch2/catch_test_macros.hpp>

#include "arpeggiator/LaneCommands.h"
#include "arpeggiator/LaneOrder.h"
#include "arpeggiator/PatternDocument.h"
#include "sequencing/UndoManager.h"

#include <string>

// M21 LaneOrder / M27 MoveLaneCommand, SetLaneNameCommand (S-SEQ-408, 24.2.4, 24.2.6, D-SEQ-65).

using namespace phu::arpeggiator;
using namespace phu::sequencing;
using namespace phu::sequencing::constants;

namespace {

class FakeOrderAccess final : public LaneOrderAccess {
public:
    [[nodiscard]] LaneOrder get() const override { return order_; }
    void set(const LaneOrder& order) override { order_ = order; }

private:
    LaneOrder order_;
};

class FakeLaneAccess final : public LaneStateAccess {
public:
    FakeLaneAccess() {
        for (int i = 0; i < lanes::laneCount; ++i) {
            lanes_[static_cast<std::size_t>(i)] = defaultLaneState(i);
        }
    }
    [[nodiscard]] LaneState get(int lane) const override { return lanes_[static_cast<std::size_t>(lane)]; }
    void set(int lane, const LaneState& state) override { lanes_[static_cast<std::size_t>(lane)] = state; }

private:
    std::array<LaneState, lanes::laneCount> lanes_;
};

// Wrapper keeps the Catch2 string_view guard satisfied (the identifier `name` is flagged).
std::string nameOf(const LaneDocument& document) { return std::string(document.name); }

}  // namespace

TEST_CASE("LaneOrder: identity, lookup and validity", "[M21][REQ-SEQ-240007]") {
    const LaneOrder order;
    for (int i = 0; i < lanes::laneCount; ++i) {
        CHECK(order.laneAt(i) == i);
        CHECK(order.positionOf(i) == i);
    }
    CHECK(order.isValid());

    LaneOrder broken;
    broken.positions[1] = 0;  // duplicate
    CHECK_FALSE(broken.isValid());
    CHECK(broken.sanitized() == LaneOrder{});
    broken.positions[1] = 99;
    CHECK_FALSE(broken.isValid());
}

TEST_CASE("LaneOrder: moved shifts the lanes in between", "[M21][REQ-SEQ-240007]") {
    const LaneOrder order;
    const auto up = order.moved(2, 0);  // lane 3 to the top
    CHECK(up.laneAt(0) == 2);
    CHECK(up.laneAt(1) == 0);
    CHECK(up.laneAt(2) == 1);
    CHECK(up.laneAt(3) == 3);
    CHECK(up.isValid());

    const auto down = order.moved(0, 3);
    CHECK(down.laneAt(0) == 1);
    CHECK(down.laneAt(3) == 0);
    CHECK(down.positionOf(0) == 3);

    CHECK(order.moved(4, 4) == order);
    CHECK(order.moved(-1, 2) == order);
    CHECK(order.moved(2, lanes::laneCount) == order);
}

TEST_CASE("MoveLaneCommand: undo/redo restore the order and touch no lane", "[M27][REQ-SEQ-240007]") {
    FakeOrderAccess access;
    UndoManager manager;
    manager.execute(std::make_unique<MoveLaneCommand>(access, 2, 1));
    CHECK(access.get().laneAt(1) == 2);
    CHECK(access.get().laneAt(2) == 1);
    manager.undo();
    CHECK(access.get() == LaneOrder{});
    manager.redo();
    CHECK(access.get().laneAt(1) == 2);
}

TEST_CASE("PatternDocument: order is document state, names are stored per lane", "[M21][REQ-SEQ-240007][REQ-SEQ-240008]") {
    PatternDocument document;
    CHECK(document.laneOrder() == LaneOrder{});
    CHECK(nameOf(document.lane(0)).empty());

    document.setLaneOrder(LaneOrder{}.moved(0, 7));
    CHECK(document.laneOrder().laneAt(7) == 0);
    document.setLaneOrder(LaneOrder{{0, 0, 0, 0, 0, 0, 0, 0}});  // invalid: ignored, back to ascending
    CHECK(document.laneOrder() == LaneOrder{});

    const auto before = document.revision();
    document.setLaneName(1, "Bass");
    CHECK(nameOf(document.lane(1)) == "Bass");
    CHECK(nameOf(document.lane(0)).empty());
    CHECK(document.revision() > before);
}

TEST_CASE("SetLaneNameCommand: truncates to 24 characters, undoable, pasted with the lane", "[M27][REQ-SEQ-240008]") {
    FakeLaneAccess access;
    UndoManager manager;
    manager.execute(std::make_unique<SetLaneNameCommand>(access, 1, std::string(40, 'x')));
    CHECK(nameOf(access.get(1).document) == std::string(lanes::maximumNameLength, 'x'));
    manager.undo();
    CHECK(nameOf(access.get(1).document).empty());
    manager.redo();

    manager.execute(std::make_unique<PasteLaneCommand>(access, 4, access.get(1)));
    CHECK(nameOf(access.get(4).document) == std::string(lanes::maximumNameLength, 'x'));
}
