#pragma once

#include "arpeggiator/LaneState.h"

#include <optional>

namespace phu::plugin {

// Session-local lane clipboard (S-SEQ-240205, D-SEQ-64): at most one LaneState, never serialized, not cleared by
// state/preset load. Message thread only. [MT]
class LaneClipboard final {
public:
    void copy(const arpeggiator::LaneState& lane) { content_ = lane; }
    [[nodiscard]] bool hasContent() const noexcept { return content_.has_value(); }
    // nullptr while empty.
    [[nodiscard]] const arpeggiator::LaneState* get() const noexcept { return content_ ? &*content_ : nullptr; }

private:
    std::optional<arpeggiator::LaneState> content_;
};

}  // namespace phu::plugin
