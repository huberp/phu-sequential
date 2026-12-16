#pragma once

#include "sequencing/RandomGrid.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <array>
#include <functional>

namespace phu::plugin::editor {

// Parameter input of RandomGridCommand (spec 24.2.2, 14; D-SEQ-66): target length, entry count, allowed note values
// (plain/dotted/triplet per denominator) and seed. Every change runs checkRandomGrid; while it fails the reason is
// shown and Apply is disabled. Apply calls the handler and closes the enclosing call-out. [MT]
class RandomGridPanel final : public juce::Component {
public:
    using ApplyHandler = std::function<void(const sequencing::RandomGridParameters&)>;

    explicit RandomGridPanel(ApplyHandler onApply);

    void resized() override;

    // Current inputs as command parameters.
    [[nodiscard]] sequencing::RandomGridParameters parameters() const;

private:
    void refresh();

    static constexpr std::size_t valueCount = sequencing::randomGridDenominatorCount * sequencing::subdivisionCount;

    juce::Label title_;
    juce::Label targetLabel_;
    juce::ComboBox target_;
    juce::Label entryLabel_;
    juce::Slider entryCount_;
    juce::Label seedLabel_;
    juce::Slider seed_;
    std::array<juce::Label, sequencing::randomGridDenominatorCount> denominatorLabels_;
    std::array<juce::Label, sequencing::subdivisionCount> subdivisionLabels_;
    std::array<juce::ToggleButton, valueCount> allowed_;
    juce::Label status_;
    juce::TextButton apply_{"Apply"};
    std::array<sequencing::TickCount, 64> targetTicks_{};
    ApplyHandler onApply_;
};

}  // namespace phu::plugin::editor
