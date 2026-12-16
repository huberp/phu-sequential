#pragma once

#include "LaneEditHistory.h"
#include "arpeggiator/DisplayScale.h"
#include "arpeggiator/LaneConfiguration.h"
#include "arpeggiator/PatternDocument.h"
#include "editor/LaneControlStrip.h"
#include "editor/StepDisplay.h"
#include "editor/TextGridField.h"

#include <juce_audio_processors/juce_audio_processors.h>

#include <cstdint>
#include <functional>
#include <string>

namespace phu::plugin::editor {

// One lane: sidebar + control strip | text grid field above the step display; lane number badge in lane color. [MT]
class LaneRow final : public juce::Component {
public:
    // Creates a lane row with a callback for its transient solo control (spec S-SEQ-407).
    LaneRow(juce::AudioProcessorValueTreeState&, LaneEditHistory&, int laneIndex,
            LaneControlStrip::SoloClickHandler);

    // Updates the visual mute and solo states from the current parameters and solo mask.
    void update(const arpeggiator::LaneParameters&, const arpeggiator::LaneDocument&,
                const arpeggiator::LaneDisplayGeometry&, std::uint32_t soloMask);
    // Drag-and-drop reordering (S-SEQ-14): dragging the badge asks to move by a number of rows; the row itself
    // never changes the order.
    using MoveHandler = std::function<void(int fromLane, int rowOffset)>;
    void setMoveHandlers(MoveHandler dropHandler, LaneControlStrip::MoveHandler stepHandler);
    void setHeader(const std::string& name, bool canMoveUp, bool canMoveDown)
    {
        strip_.setHeader(name, canMoveUp, canMoveDown);
    }
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;
    void setScrollOffset(int pixels) { stepDisplay_.setScrollOffset(pixels); }
    void setCurrentStep(int stepIndex) { stepDisplay_.setCurrentStep(stepIndex); }

    void paint(juce::Graphics&) override;
    void resized() override;

private:
    int laneIndex_;
    MoveHandler dropHandler_;
    bool draggingBadge_ = false;
    juce::Colour laneColour_;
    LaneControlStrip strip_;
    TextGridField textGrid_;
    StepDisplay stepDisplay_;
};

}  // namespace phu::plugin::editor
