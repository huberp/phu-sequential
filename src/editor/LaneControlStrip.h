#pragma once

#include "LaneEditHistory.h"
#include "arpeggiator/LaneConfiguration.h"
#include "editor/EditorControls.h"
#include "editor/EditorLayout.h"

#include <juce_audio_processors/juce_audio_processors.h>

#include <initializer_list>
#include <functional>
#include <memory>
#include <string>
#include <utility>

namespace phu::plugin::editor {

// Swatch button; click opens a CallOutBox with a ColourSelector (no alpha). Affects only this lane (S-SEQ-14). [MT]
class LaneColorPicker final : public juce::Component {
public:
    LaneColorPicker(LaneEditHistory&, int laneIndex);

    void setColour(juce::Colour);
    void paint(juce::Graphics&) override;
    void mouseUp(const juce::MouseEvent&) override;

private:
    LaneEditHistory& edits_;
    int laneIndex_;
    juce::Colour colour_;
};

// All lane parameters via APVTS attachments (S-SEQ-12, 14). Lays itself out into the regions of a lane row. [MT]
class LaneControlStrip final {
public:
    using SoloClickHandler = std::function<void(bool soloOnly)>;

    // Creates the strip and routes solo clicks to the owning processor (spec S-SEQ-407).
    LaneControlStrip(juce::AudioProcessorValueTreeState&, LaneEditHistory&, int laneIndex,
                     SoloClickHandler, juce::Component& parent);

    // Requests moving this lane one display position up (-1) or down (+1) (S-SEQ-408).
    using MoveHandler = std::function<void(int delta)>;
    void setMoveHandler(MoveHandler handler) { moveHandler_ = std::move(handler); }
    // Name field text (empty shows "Lane N") and Up/Down availability (S-SEQ-14).
    void setHeader(const std::string& name, bool canMoveUp, bool canMoveDown);

    void layOut(const layout::LaneRowRegions&);
    // Enabled/visible states derived from the lane parameters (S-SEQ-14, D-SEQ-46).
    // isSoloed is supplied by the owning processor's transient solo state (spec S-SEQ-407).
    void update(const arpeggiator::LaneParameters&, juce::Colour laneColour, bool isSoloed);

private:
    juce::AudioProcessorValueTreeState& apvts_;
    LaneEditHistory& edits_;
    int laneIndex_;
    SoloClickHandler soloClickHandler_;
    MoveHandler moveHandler_;
    void commitName();
    juce::TextEditor nameEditor_;
    juce::TextButton moveUp_{juce::String::fromUTF8("\xe2\x96\xb2")};
    juce::TextButton moveDown_{juce::String::fromUTF8("\xe2\x96\xbc")};

    juce::TextButton mute_{"M"};
    juce::TextButton solo_{"S"};
    juce::TextButton latch_{"L"};
    juce::ComboBox inputMode_;
    juce::Slider followIndex_;
    juce::Slider followChannel_;
    juce::Slider outputChannel_;
    juce::Slider transpose_;
    juce::Slider gate_;
    juce::TextButton timingBase_{"Base"};
    juce::TextButton timingGrid_{"Grid"};
    juce::ComboBox laneCommands_;
    juce::ComboBox baseTiming_;
    juce::ComboBox subdivision_;
    juce::Slider swing_;
    juce::Slider stepCount_;
    juce::ComboBox velocityMode_;
    juce::ComboBox restartMode_;      // spec 4.9, D-SEQ-68
    juce::ComboBox restartQuantize_;
    LaneColorPicker colorPicker_;

    std::unique_ptr<juce::ButtonParameterAttachment> muteAttachment_;
    std::unique_ptr<juce::ButtonParameterAttachment> latchAttachment_;
    std::unique_ptr<juce::ComboBoxParameterAttachment> inputModeAttachment_;
    std::unique_ptr<juce::SliderParameterAttachment> followIndexAttachment_;
    std::unique_ptr<juce::SliderParameterAttachment> followChannelAttachment_;
    std::unique_ptr<juce::SliderParameterAttachment> outputChannelAttachment_;
    std::unique_ptr<juce::SliderParameterAttachment> transposeAttachment_;
    std::unique_ptr<juce::SliderParameterAttachment> gateAttachment_;
    std::unique_ptr<juce::ParameterAttachment> timingSourceAttachment_;
    std::unique_ptr<juce::ComboBoxParameterAttachment> baseTimingAttachment_;
    std::unique_ptr<juce::ComboBoxParameterAttachment> subdivisionAttachment_;
    std::unique_ptr<juce::SliderParameterAttachment> swingAttachment_;
    std::unique_ptr<juce::SliderParameterAttachment> stepCountAttachment_;
    std::unique_ptr<juce::ComboBoxParameterAttachment> velocityModeAttachment_;
    std::unique_ptr<juce::ComboBoxParameterAttachment> restartModeAttachment_;
    std::unique_ptr<juce::ComboBoxParameterAttachment> restartQuantizeAttachment_;
};

}  // namespace phu::plugin::editor
