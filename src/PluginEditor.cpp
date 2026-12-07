#include "PluginEditor.h"

#include "PluginProcessor.h"
#include "arpeggiator/ConfigurationBuilder.h"
#include "arpeggiator/LaneConfiguration.h"
#include "editor/DonationInfo.h"
#include "editor/EditorLayout.h"
#include "sequencing/StepTiming.h"

#include <algorithm>

namespace layout = phu::plugin::editor::layout;
namespace editor_constants = phu::sequencing::constants::editor;
using phu::sequencing::constants::lanes::laneCount;

PluginEditor::PluginEditor(PluginProcessor& processor)
    : juce::AudioProcessorEditor(&processor), processorRef(processor), parameterReader_(processor.parameters()),
      globalBar_(processor.parameters(), processor.presetManager(), processor.laneEditHistory()),
      supportLink_(&phu::plugin::editor::openDonationPage), aboutPanel_(&phu::plugin::editor::openDonationPage)
{
    setLookAndFeel(&lookAndFeel_);
    setWantsKeyboardFocus(true);
    addAndMakeVisible(globalBar_);
    addAndMakeVisible(supportLink_);
    addChildComponent(aboutPanel_);  // non-modal overlay, hidden until About is clicked
    globalBar_.onAboutClicked = [this] {
        aboutPanel_.setVisible(!aboutPanel_.isVisible());
        if (aboutPanel_.isVisible()) {
            aboutPanel_.toFront(true);
        }
    };

    for (int lane = 0; lane < laneCount; ++lane) {
        auto row = std::make_unique<phu::plugin::editor::LaneRow>(
            processor.parameters(), processor.laneEditHistory(), lane,
            [this, lane](bool soloOnly) { processorRef.soloButtonClicked(lane, soloOnly); });
        row->setMoveHandlers(
            [this](int fromLane, int rowOffset) {
                const int from = document_.laneOrder().positionOf(fromLane);
                moveLaneTo(from, from + rowOffset);
            },
            [this, lane](int delta) {
                const int from = document_.laneOrder().positionOf(lane);
                moveLaneTo(from, from + delta);
            });
        laneContainer_.addAndMakeVisible(*row);
        laneRows_[static_cast<std::size_t>(lane)] = std::move(row);
    }
    laneViewport_.setViewedComponent(&laneContainer_, false);
    laneViewport_.setScrollBarsShown(true, false);
    addAndMakeVisible(laneViewport_);

    stepAreaScrollBar_.setAutoHide(false);
    stepAreaScrollBar_.addListener(this);
    addChildComponent(stepAreaScrollBar_);

    setResizable(true, true);
    setResizeLimits(editor_constants::minimumWidth, editor_constants::minimumHeight, editor_constants::maximumWidth,
                    editor_constants::maximumHeight);
    setSize(editor_constants::defaultWidth, editor_constants::defaultHeight);

    processor.patternStore().addChangeListener(this);
    startTimerHz(editor_constants::statusRefreshHz);
}

PluginEditor::~PluginEditor()
{
    stopTimer();
    processorRef.patternStore().removeChangeListener(this);
    stepAreaScrollBar_.removeListener(this);
    setLookAndFeel(nullptr);
}

bool PluginEditor::keyPressed(const juce::KeyPress& key)
{
    const auto cmd = juce::ModifierKeys::commandModifier;
    const auto shift = juce::ModifierKeys::shiftModifier;
    auto& history = processorRef.laneEditHistory();
    if (key == juce::KeyPress('z', cmd, 0)) {
        history.undo();
        return true;
    }
    if (key == juce::KeyPress('z', cmd | shift, 0) || key == juce::KeyPress('y', cmd, 0)) {
        history.redo();
        return true;
    }
    return false;
}

void PluginEditor::paint(juce::Graphics& g)
{
    g.fillAll(getLookAndFeel().findColour(juce::ResizableWindow::backgroundColourId));
}

void PluginEditor::resized()
{
    auto area = getLocalBounds();
    globalBar_.setBounds(area.removeFromTop(editor_constants::globalBarHeight));

    supportLink_.setBounds(area.removeFromBottom(layout::footerHeight).reduced(layout::margin, 0));
    aboutPanel_.setBounds(
        getLocalBounds().withSizeKeepingCentre(layout::aboutPanelWidth, layout::aboutPanelHeight));

    auto scrollBarArea = area.removeFromBottom(layout::scrollBarThickness);
    laneViewport_.setBounds(area);

    const int rowWidth = laneViewport_.getMaximumVisibleWidth();
    laneContainer_.setSize(rowWidth, layout::laneContainerHeight());
    for (int lane = 0; lane < laneCount; ++lane) {
        laneRows_[static_cast<std::size_t>(lane)]->setBounds(
            0, document_.laneOrder().positionOf(lane) * editor_constants::laneRowHeight, rowWidth,
            editor_constants::laneRowHeight);
    }

    const auto stepArea = layout::computeLaneRowRegions({0, 0, rowWidth, editor_constants::laneRowHeight}).stepArea;
    stepAreaScrollBar_.setBounds(scrollBarArea.withX(stepArea.getX()).withWidth(stepArea.getWidth()));
    refresh();
}

void PluginEditor::changeListenerCallback(juce::ChangeBroadcaster*)
{
    documentDirty_ = true;
}

void PluginEditor::timerCallback()
{
    globalBar_.refreshUndoState();
    refresh();
    for (int lane = 0; lane < laneCount; ++lane) {
        laneRows_[static_cast<std::size_t>(lane)]->setCurrentStep(processorRef.currentStepIndex(lane));
    }
}

void PluginEditor::scrollBarMoved(juce::ScrollBar*, double newRangeStart)
{
    for (auto& row : laneRows_) {
        row->setScrollOffset(static_cast<int>(newRangeStart));
    }
}

// Parameters change without notification to the editor, so the lane view state is rebuilt on every tick.
void PluginEditor::refresh()
{
    if (documentDirty_) {
        const auto previousOrder = document_.laneOrder();
        document_ = processorRef.patternStore().copyDocument();
        documentDirty_ = false;
        if (!(previousOrder == document_.laneOrder())) {
            resized();  // re-lays out the rows by display position, then calls refresh() again
            return;
        }
    }
    const auto configuration = phu::arpeggiator::buildConfiguration(parameterReader_.read());
    const auto soloMask = processorRef.soloMask();

    std::array<phu::sequencing::GridLayout, laneCount> layouts;
    for (int lane = 0; lane < laneCount; ++lane) {
        const auto index = static_cast<std::size_t>(lane);
        layouts[index] = phu::arpeggiator::makeActiveGridLayout(
            configuration.lanes[index], document_.lane(lane).pattern.appliedTextGrid);
    }

    const int stepAreaWidth = layout::stepAreaWidth(laneViewport_.getMaximumVisibleWidth());
    scale_ = phu::arpeggiator::computeDisplayScale(layouts, static_cast<double>(stepAreaWidth));
    for (int lane = 0; lane < laneCount; ++lane) {
        const auto index = static_cast<std::size_t>(lane);
        const int position = document_.laneOrder().positionOf(lane);
        laneRows_[index]->setHeader(document_.lane(lane).name, position > 0, position < laneCount - 1);
        laneRows_[index]->update(configuration.lanes[index], document_.lane(lane), scale_.lanes[index], soloMask);
    }
    updateScrollBar(stepAreaWidth);
}

void PluginEditor::moveLaneTo(int from, int to)
{
    to = std::clamp(to, 0, laneCount - 1);
    if (processorRef.laneEditHistory().moveLane(from, to)) {
        documentDirty_ = true;
        refresh();
    }
}

void PluginEditor::updateScrollBar(int stepAreaWidth)
{
    const double content = std::max(scale_.contentWidthPixels, static_cast<double>(stepAreaWidth));
    const bool needed = scale_.contentWidthPixels > stepAreaWidth;
    stepAreaScrollBar_.setVisible(needed);
    stepAreaScrollBar_.setRangeLimits(0.0, content);
    stepAreaScrollBar_.setCurrentRange(needed ? stepAreaScrollBar_.getCurrentRangeStart() : 0.0,
                                       static_cast<double>(stepAreaWidth));
}
