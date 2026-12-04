#include "editor/LaneRow.h"

#include "editor/EditorLayout.h"
#include "editor/EditorLookAndFeel.h"
#include "LaneSoloState.h"

#include <cmath>
#include <utility>

namespace phu::plugin::editor {

LaneRow::LaneRow(juce::AudioProcessorValueTreeState& apvts, LaneEditHistory& edits, int laneIndex,
                 LaneControlStrip::SoloClickHandler soloClickHandler)
    : laneIndex_(laneIndex), strip_(apvts, edits, laneIndex, std::move(soloClickHandler), *this),
      textGrid_(edits, laneIndex),
      stepDisplay_(edits, laneIndex)
{
    addAndMakeVisible(textGrid_);
    addAndMakeVisible(stepDisplay_);
}

void LaneRow::update(const arpeggiator::LaneParameters& parameters, const arpeggiator::LaneDocument& document,
                     const arpeggiator::LaneDisplayGeometry& geometry, std::uint32_t soloMask)
{
    const auto colour = juce::Colour(document.color.red, document.color.green, document.color.blue);
    if (colour != laneColour_) {
        laneColour_ = colour;
        repaint();
    }
    strip_.update(parameters, colour, LaneSoloState::isSoloed(soloMask, laneIndex_));
    textGrid_.setText(document.textGridText);
    const bool muted = parameters.mute || LaneSoloState::mutesLane(soloMask, laneIndex_);
    stepDisplay_.setState({geometry, document.pattern.steps, parameters.velocityMode, colour, muted});
}

void LaneRow::setMoveHandlers(MoveHandler dropHandler, LaneControlStrip::MoveHandler stepHandler)
{
    dropHandler_ = std::move(dropHandler);
    strip_.setMoveHandler(std::move(stepHandler));
}

void LaneRow::mouseDown(const juce::MouseEvent& event)
{
    const auto badge = layout::computeLaneRowRegions(getLocalBounds())
                           .sidebar.withSize(layout::controlHeight, layout::controlHeight);
    draggingBadge_ = badge.contains(event.getPosition());
    if (draggingBadge_) {
        setMouseCursor(juce::MouseCursor::DraggingHandCursor);
    }
}

void LaneRow::mouseDrag(const juce::MouseEvent&) {}

void LaneRow::mouseUp(const juce::MouseEvent& event)
{
    if (!draggingBadge_) {
        return;
    }
    draggingBadge_ = false;
    setMouseCursor(juce::MouseCursor::NormalCursor);
    const int rowHeight = getHeight();
    if (rowHeight > 0 && dropHandler_) {
        const int delta = static_cast<int>(std::floor(static_cast<double>(event.getPosition().y) / rowHeight));
        dropHandler_(laneIndex_, delta);  // rows relative to the dragged row
    }
}

void LaneRow::paint(juce::Graphics& g)
{
    const auto regions = layout::computeLaneRowRegions(getLocalBounds());
    g.setColour(EditorLookAndFeel::panel().withAlpha(0.35f));
    g.fillRect(getLocalBounds().withTrimmedBottom(1));

    const auto badge = regions.sidebar.withSize(layout::controlHeight, layout::controlHeight);
    g.setColour(laneColour_);
    g.fillRoundedRectangle(badge.toFloat(), 3.0f);
    g.setColour(juce::Colours::black);
    g.setFont(juce::FontOptions(14.0f, juce::Font::bold));
    g.drawText(juce::String(laneIndex_ + 1), badge, juce::Justification::centred, false);
}

void LaneRow::resized()
{
    const auto regions = layout::computeLaneRowRegions(getLocalBounds());
    strip_.layOut(regions);
    textGrid_.setBounds(regions.textGrid.withTrimmedLeft(layout::timingSourceButtonWidth + layout::gap));
    stepDisplay_.setBounds(regions.stepArea);
}

}  // namespace phu::plugin::editor
