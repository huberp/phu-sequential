#include "editor/LaneControlStrip.h"

#include "ParameterIds.h"
#include "editor/RandomGridPanel.h"
#include "sequencing/Constants.h"
#include "sequencing/sources/SourceSelection.h"

#include <cstdint>
#include <random>
#include <string>
#include <utility>
#include <vector>

namespace phu::plugin::editor {

namespace {

using parameter_ids::LaneParameter;

enum LaneCommandItem {
    reverseSteps = 1,
    rotateLeft,
    rotateRight,
    invertSteps,
    clearLane,
    fillLane,
    fillRandom,
    arithmeticSequence,
    euclideanPattern,
    randomGrid,
    copyLane,
    pasteLane
};

juce::RangedAudioParameter& parameterOf(juce::AudioProcessorValueTreeState& apvts, int lane, LaneParameter parameter)
{
    return *apvts.getParameter(parameter_ids::laneParameterId(lane, parameter));
}

void styleToggle(juce::TextButton& button)
{
    button.setClickingTogglesState(true);
}

// Parameter input of a pattern generation command (spec 24.2.2): one integer field per parameter and an Apply button.
// Apply executes the command through the callback and closes the call-out; the values are clamped by the command.
class CommandParameterPanel final : public juce::Component {
public:
    struct Field {
        juce::String label;
        double minimum;
        double maximum;
        double initial;
    };
    using ApplyHandler = std::function<void(const std::vector<std::int64_t>&)>;

    CommandParameterPanel(const juce::String& title, const std::vector<Field>& fields, ApplyHandler onApply)
        : onApply_(std::move(onApply))
    {
        title_.setText(title, juce::dontSendNotification);
        title_.setFont(juce::FontOptions(14.0f, juce::Font::bold));
        addAndMakeVisible(title_);
        for (const auto& field : fields) {
            auto& row = rows_.emplace_back(std::make_unique<Row>());
            row->label.setText(field.label, juce::dontSendNotification);
            row->slider.setName(field.label);
            row->slider.setSliderStyle(juce::Slider::LinearBar);
            row->slider.setTextBoxStyle(juce::Slider::TextBoxLeft, false, 80, 20);
            row->slider.setRange(field.minimum, field.maximum, 1.0);
            row->slider.setNumDecimalPlacesToDisplay(0);
            row->slider.setValue(field.initial, juce::dontSendNotification);
            addAndMakeVisible(row->label);
            addAndMakeVisible(row->slider);
        }
        apply_.onClick = [this] {
            std::vector<std::int64_t> values;
            for (const auto& row : rows_) {
                values.push_back(static_cast<std::int64_t>(row->slider.getValue()));
            }
            onApply_(values);
            if (auto* box = findParentComponentOfClass<juce::CallOutBox>()) {
                box->dismiss();
            }
        };
        addAndMakeVisible(apply_);
        setSize(260, 40 + static_cast<int>(rows_.size()) * 28 + 36);
    }

    void resized() override
    {
        auto area = getLocalBounds().reduced(8);
        title_.setBounds(area.removeFromTop(24));
        for (auto& row : rows_) {
            auto line = area.removeFromTop(28);
            row->label.setBounds(line.removeFromLeft(90));
            row->slider.setBounds(line.reduced(0, 2));
        }
        apply_.setBounds(area.removeFromBottom(26).removeFromRight(80));
    }

private:
    struct Row {
        juce::Label label;
        juce::Slider slider;
    };
    juce::Label title_;
    std::vector<std::unique_ptr<Row>> rows_;
    juce::TextButton apply_{"Apply"};
    ApplyHandler onApply_;
};

void showCommandPanel(juce::Component& anchor, const juce::String& title,
                      const std::vector<CommandParameterPanel::Field>& fields, CommandParameterPanel::ApplyHandler onApply)
{
    juce::CallOutBox::launchAsynchronously(std::make_unique<CommandParameterPanel>(title, fields, std::move(onApply)),
                                           anchor.getScreenBounds(), nullptr);
}

}  // namespace

LaneColorPicker::LaneColorPicker(LaneEditHistory& edits, int laneIndex) : edits_(edits), laneIndex_(laneIndex) {}

void LaneColorPicker::setColour(juce::Colour colour)
{
    if (colour != colour_) {
        colour_ = colour;
        repaint();
    }
}

void LaneColorPicker::paint(juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat().reduced(1.0f);
    g.setColour(colour_);
    g.fillRoundedRectangle(bounds, 3.0f);
    g.setColour(juce::Colours::white.withAlpha(0.7f));
    g.drawRoundedRectangle(bounds, 3.0f, 1.0f);
    g.setFont(12.0f);
    g.drawText(juce::String::fromUTF8("Color \xe2\x96\xbe"), getLocalBounds(), juce::Justification::centred, false);
}

void LaneColorPicker::mouseUp(const juce::MouseEvent& event)
{
    if (!getLocalBounds().contains(event.getPosition())) {
        return;
    }

    class Picker final : public juce::Component, private juce::ChangeListener {
    public:
        Picker(LaneEditHistory& edits, int lane, juce::Colour initial)
            : selector_(juce::ColourSelector::showColourspace | juce::ColourSelector::showSliders, 4, 4),
              edits_(edits), lane_(lane)
        {
            selector_.setCurrentColour(initial, juce::dontSendNotification);
            selector_.addChangeListener(this);
            addAndMakeVisible(selector_);
            setSize(240, 260);
        }
        ~Picker() override
        {
            selector_.removeChangeListener(this);
            edits_.endGesture();
        }
        void resized() override { selector_.setBounds(getLocalBounds()); }

    private:
        void changeListenerCallback(juce::ChangeBroadcaster*) override
        {
            const auto colour = selector_.getCurrentColour();
            const arpeggiator::LaneColor color{colour.getRed(), colour.getGreen(), colour.getBlue()};
            const int lane = lane_;
            edits_.executeCoalesced("laneColor" + std::to_string(lane), [lane, color](arpeggiator::LaneStateAccess& access) {
                return std::make_unique<arpeggiator::SetLaneColorCommand>(access, lane, color);
            });
        }
        juce::ColourSelector selector_;
        LaneEditHistory& edits_;
        int lane_;
    };

    juce::CallOutBox::launchAsynchronously(std::make_unique<Picker>(edits_, laneIndex_, colour_),
                                           getScreenBounds(), nullptr);
}

LaneControlStrip::LaneControlStrip(juce::AudioProcessorValueTreeState& apvts, LaneEditHistory& edits, int laneIndex,
                                   SoloClickHandler soloClickHandler, juce::Component& parent)
    : apvts_(apvts), edits_(edits), laneIndex_(laneIndex), soloClickHandler_(std::move(soloClickHandler)),
      colorPicker_(edits, laneIndex)
{
    for (auto* component : std::initializer_list<juce::Component*>{
             &mute_, &solo_, &latch_, &inputMode_, &followIndex_, &followChannel_, &outputChannel_, &transpose_,
             &gate_, &timingBase_, &timingGrid_, &laneCommands_, &baseTiming_, &subdivision_, &swing_, &stepCount_,
             &velocityMode_, &restartMode_, &restartQuantize_, &colorPicker_, &nameEditor_, &moveUp_, &moveDown_}) {
        parent.addAndMakeVisible(*component);
    }
    nameEditor_.setMultiLine(false);
    nameEditor_.setReturnKeyStartsNewLine(false);
    nameEditor_.setInputRestrictions(sequencing::constants::lanes::maximumNameLength);
    nameEditor_.setTextToShowWhenEmpty("Lane " + juce::String(laneIndex + 1), juce::Colours::grey);
    nameEditor_.onReturnKey = [this] { commitName(); };
    nameEditor_.onFocusLost = [this] { commitName(); };
    moveUp_.setTooltip("Move lane up");
    moveDown_.setTooltip("Move lane down");
    moveUp_.onClick = [this] { if (moveHandler_) moveHandler_(-1); };
    moveDown_.onClick = [this] { if (moveHandler_) moveHandler_(1); };
    laneCommands_.setName("Lane commands");
    laneCommands_.setTextWhenNothingSelected("Lane commands");
    laneCommands_.addItem("Reverse", reverseSteps);
    laneCommands_.addItem("Rotate left", rotateLeft);
    laneCommands_.addItem("Rotate right", rotateRight);
    laneCommands_.addItem("Invert", invertSteps);
    laneCommands_.addItem("Clear lane", clearLane);
    laneCommands_.addItem("Fill lane", fillLane);
    laneCommands_.addSeparator();
    laneCommands_.addItem("Fill random...", fillRandom);
    laneCommands_.addItem("Arithmetic sequence...", arithmeticSequence);
    laneCommands_.addItem("Euclidean pattern...", euclideanPattern);
    laneCommands_.addItem("Random grid...", randomGrid);
    laneCommands_.addSeparator();
    laneCommands_.addItem("Copy lane", copyLane);
    laneCommands_.addItem("Paste lane", pasteLane);
    laneCommands_.setItemEnabled(pasteLane, edits.clipboard().hasContent());
    laneCommands_.onChange = [this, &edits] {
        const int selected = laneCommands_.getSelectedId();
        const bool enabled = laneCommands_.isItemEnabled(selected);
        laneCommands_.setSelectedId(0, juce::dontSendNotification);
        if (!enabled) {
            return;
        }
        const int lane = laneIndex_;
        switch (selected) {
        case reverseSteps:
            edits.execute([lane](arpeggiator::LaneStateAccess& access) {
                return std::make_unique<arpeggiator::ReverseStepsCommand>(access, lane);
            });
            break;
        case rotateLeft:
        case rotateRight:
            edits.execute([lane, selected](arpeggiator::LaneStateAccess& access) {
                return std::make_unique<arpeggiator::RotateStepsCommand>(access, lane, selected == rotateLeft ? -1 : 1);
            });
            break;
        case invertSteps:
            edits.execute([lane](arpeggiator::LaneStateAccess& access) {
                return std::make_unique<arpeggiator::InvertStepsCommand>(access, lane);
            });
            break;
        case clearLane:
            edits.execute([lane](arpeggiator::LaneStateAccess& access) {
                return std::make_unique<arpeggiator::ClearLaneCommand>(access, lane);
            });
            break;
        case fillLane:
            edits.execute([lane](arpeggiator::LaneStateAccess& access) {
                return std::make_unique<arpeggiator::FillLaneCommand>(access, lane);
            });
            break;
        case fillRandom:
            showCommandPanel(laneCommands_, "Fill random", {{"Probability %", 0, 100, 50}, {"Seed", 0, 4294967295.0, double(std::random_device{}())}},
                             [lane, &edits](const std::vector<std::int64_t>& v) {
                                 edits.execute([&](arpeggiator::LaneStateAccess& access) {
                                     return std::make_unique<arpeggiator::FillRandomCommand>(
                                         access, lane, static_cast<int>(v[0]), static_cast<std::uint32_t>(v[1]));
                                 });
                             });
            break;
        case arithmeticSequence:
            showCommandPanel(laneCommands_, "Arithmetic sequence",
                             {{"Start", -1000, 1000, 1}, {"Difference", -1000, 1000, 1},
                              {"Count", 1, sequencing::constants::lanes::maximumStepCount, 8}},
                             [lane, &edits](const std::vector<std::int64_t>& v) {
                                 edits.execute([&](arpeggiator::LaneStateAccess& access) {
                                     return std::make_unique<arpeggiator::ArithmeticSequenceCommand>(
                                         access, lane, static_cast<int>(v[0]), static_cast<int>(v[1]),
                                         static_cast<int>(v[2]));
                                 });
                             });
            break;
        case euclideanPattern:
            showCommandPanel(laneCommands_, "Euclidean pattern",
                             {{"Hits", 0, sequencing::constants::lanes::maximumStepCount, 3},
                              {"Steps", 1, sequencing::constants::lanes::maximumStepCount, 8},
                              {"Rotation", -63, 63, 0}},
                             [lane, &edits](const std::vector<std::int64_t>& v) {
                                 edits.execute([&](arpeggiator::LaneStateAccess& access) {
                                     return std::make_unique<arpeggiator::EuclideanPatternCommand>(
                                         access, lane, static_cast<int>(v[0]), static_cast<int>(v[1]),
                                         static_cast<int>(v[2]));
                                 });
                             });
            break;
        case randomGrid:
            juce::CallOutBox::launchAsynchronously(
                std::make_unique<RandomGridPanel>([lane, &edits](const sequencing::RandomGridParameters& parameters) {
                    arpeggiator::CommandArguments args;
                    args.numbers = {static_cast<int>(parameters.targetTicks), parameters.entryCount,
                                    static_cast<int>(parameters.allowed.to_ulong()), static_cast<int>(parameters.seed)};
                    edits.execute("RandomGrid", lane, args);
                }),
                laneCommands_.getScreenBounds(), nullptr);
            break;
        case copyLane:
            edits.copyLane(lane);
            laneCommands_.setItemEnabled(pasteLane, true);
            break;
        case pasteLane:
            edits.pasteLane(lane);
            break;
        default:
            jassertfalse;
            break;
        }
    };
    styleToggle(mute_);
    styleToggle(latch_);
    solo_.setClickingTogglesState(false);
    mute_.setColour(juce::TextButton::buttonOnColourId, juce::Colour(0xffc0392b));
    solo_.setColour(juce::TextButton::buttonOnColourId, juce::Colour(0xfff0a030));
    solo_.setColour(juce::TextButton::textColourOnId, juce::Colours::black);
    solo_.setName("Solo");
    solo_.setTooltip("Solo this lane; Shift-click to solo only this lane");
    solo_.onClick = [this] {
        if (soloClickHandler_) {
            soloClickHandler_(juce::ModifierKeys::getCurrentModifiers().isShiftDown());
        }
    };
    timingBase_.setRadioGroupId(1 + laneIndex);
    timingGrid_.setRadioGroupId(1 + laneIndex);
    timingBase_.setClickingTogglesState(true);
    timingGrid_.setClickingTogglesState(true);

    auto& inputModeParameter = parameterOf(apvts, laneIndex, LaneParameter::inputMode);
    populateChoices(inputMode_, inputModeParameter);
    auto& baseTimingParameter = parameterOf(apvts, laneIndex, LaneParameter::baseTiming);
    populateChoices(baseTiming_, baseTimingParameter);
    auto& subdivisionParameter = parameterOf(apvts, laneIndex, LaneParameter::subdivision);
    populateChoices(subdivision_, subdivisionParameter);
    auto& velocityParameter = parameterOf(apvts, laneIndex, LaneParameter::velocityMode);
    populateChoices(velocityMode_, velocityParameter);
    auto& restartModeParameter = parameterOf(apvts, laneIndex, LaneParameter::restartMode);
    populateChoices(restartMode_, restartModeParameter);
    auto& restartQuantizeParameter = parameterOf(apvts, laneIndex, LaneParameter::restartQuantize);
    populateChoices(restartQuantize_, restartQuantizeParameter);
    restartMode_.setTooltip("Restart: restart the pattern at step 1 when the input changes");
    restartQuantize_.setTooltip("When the restart happens: immediately or at the next step start");

    muteAttachment_ = std::make_unique<juce::ButtonParameterAttachment>(
        parameterOf(apvts, laneIndex, LaneParameter::mute), mute_);
    latchAttachment_ = std::make_unique<juce::ButtonParameterAttachment>(
        parameterOf(apvts, laneIndex, LaneParameter::latch), latch_);
    inputModeAttachment_ = std::make_unique<juce::ComboBoxParameterAttachment>(inputModeParameter, inputMode_);
    baseTimingAttachment_ = std::make_unique<juce::ComboBoxParameterAttachment>(baseTimingParameter, baseTiming_);
    subdivisionAttachment_ = std::make_unique<juce::ComboBoxParameterAttachment>(subdivisionParameter, subdivision_);
    velocityModeAttachment_ = std::make_unique<juce::ComboBoxParameterAttachment>(velocityParameter, velocityMode_);
    restartModeAttachment_ = std::make_unique<juce::ComboBoxParameterAttachment>(restartModeParameter, restartMode_);
    restartQuantizeAttachment_ =
        std::make_unique<juce::ComboBoxParameterAttachment>(restartQuantizeParameter, restartQuantize_);

    const auto attachBar = [&](juce::Slider& slider, LaneParameter parameter, const juce::String& label,
                               std::unique_ptr<juce::SliderParameterAttachment>& attachment,
                               const juce::String& suffix = {}) {
        configureBarSlider(slider, label);
        attachment = std::make_unique<juce::SliderParameterAttachment>(parameterOf(apvts, laneIndex, parameter), slider);
        setBarSliderText(slider, label, suffix);
    };
    attachBar(followIndex_, LaneParameter::followIndex, "Index", followIndexAttachment_);
    attachBar(followChannel_, LaneParameter::followChannel, "Ch", followChannelAttachment_);
    attachBar(outputChannel_, LaneParameter::outputChannel, "Out Ch", outputChannelAttachment_);
    attachBar(transpose_, LaneParameter::transpose, "Transpose", transposeAttachment_);
    attachBar(gate_, LaneParameter::gate, "Gate", gateAttachment_, "%");
    attachBar(swing_, LaneParameter::swing, "Swing", swingAttachment_, "%");
    attachBar(stepCount_, LaneParameter::stepCount, "Steps", stepCountAttachment_);

    auto& timingParameter = parameterOf(apvts, laneIndex, LaneParameter::timingSource);
    timingSourceAttachment_ = std::make_unique<juce::ParameterAttachment>(timingParameter, [this](float value) {
        const bool grid = value > 0.5f;
        timingBase_.setToggleState(!grid, juce::dontSendNotification);
        timingGrid_.setToggleState(grid, juce::dontSendNotification);
    });
    timingBase_.onClick = [this] { timingSourceAttachment_->setValueAsCompleteGesture(0.0f); };
    timingGrid_.onClick = [this] { timingSourceAttachment_->setValueAsCompleteGesture(1.0f); };
    timingSourceAttachment_->sendInitialUpdate();
}

void LaneControlStrip::commitName()
{
    const auto text = nameEditor_.getText().toStdString();
    const int lane = laneIndex_;
    edits_.executeCoalesced("laneName" + std::to_string(lane), [lane, text](arpeggiator::LaneStateAccess& access) {
        return std::make_unique<arpeggiator::SetLaneNameCommand>(access, lane, text);
    });
    edits_.endGesture();
}

void LaneControlStrip::setHeader(const std::string& name, bool canMoveUp, bool canMoveDown)
{
    if (!nameEditor_.hasKeyboardFocus(true)) {
        nameEditor_.setText(juce::String(name), juce::dontSendNotification);
    }
    moveUp_.setEnabled(canMoveUp);
    moveDown_.setEnabled(canMoveDown);
}

void LaneControlStrip::layOut(const layout::LaneRowRegions& regions)
{
    auto sidebar = regions.sidebar;
    const int badgeWidth = layout::controlHeight;
    auto top = sidebar.removeFromTop(layout::controlHeight);
    top.removeFromLeft(badgeWidth + layout::gap);  // lane number badge is painted by the lane row
    nameEditor_.setBounds(top);
    sidebar.removeFromTop(layout::gap);
    auto order = layout::splitHorizontally(sidebar.removeFromTop(layout::controlHeight), {2, 1, 1});
    colorPicker_.setBounds(order[0]);
    moveUp_.setBounds(order[1]);
    moveDown_.setBounds(order[2]);
    sidebar.removeFromTop(layout::gap);
    auto toggles = layout::splitHorizontally(sidebar.removeFromTop(layout::controlHeight), {1, 1, 1});
    mute_.setBounds(toggles[0]);
    solo_.setBounds(toggles[1]);
    latch_.setBounds(toggles[2]);
    sidebar.removeFromTop(layout::gap);
    laneCommands_.setBounds(sidebar.removeFromTop(layout::controlHeight));

    auto row1 = layout::splitHorizontally(regions.controlRow1, {3, 2, 2, 2, 2, 3, 2});
    inputMode_.setBounds(row1[0]);
    followIndex_.setBounds(row1[1]);
    followChannel_.setBounds(row1[1]);
    outputChannel_.setBounds(row1[2]);
    transpose_.setBounds(row1[3]);
    gate_.setBounds(row1[4]);
    restartMode_.setBounds(row1[5]);
    restartQuantize_.setBounds(row1[6]);

    // Base / Grid sit left of their controls, same width, one below the other (S-SEQ-14).
    auto row2Rest = regions.controlRow2;
    timingBase_.setBounds(row2Rest.removeFromLeft(layout::timingSourceButtonWidth));
    row2Rest.removeFromLeft(layout::gap);
    timingGrid_.setBounds(regions.textGrid.withWidth(layout::timingSourceButtonWidth));
    auto row2 = layout::splitHorizontally(row2Rest, {2, 2, 2, 2, 3});
    baseTiming_.setBounds(row2[0]);
    subdivision_.setBounds(row2[1]);
    swing_.setBounds(row2[2]);
    stepCount_.setBounds(row2[3]);
    velocityMode_.setBounds(row2[4]);
}

void LaneControlStrip::update(const arpeggiator::LaneParameters& parameters, juce::Colour laneColour, bool isSoloed)
{
    laneCommands_.setItemEnabled(pasteLane, edits_.clipboard().hasContent());
    // Step values exist only in the By Step, Delta By Step and Relative modes (spec 24.2.2).
    laneCommands_.setItemEnabled(arithmeticSequence, parameters.velocityMode != sequencing::VelocityMode::incoming);
    restartQuantize_.setEnabled(parameters.restartMode != arpeggiator::RestartMode::never);
    const bool chordFollow = parameters.inputMode == sequencing::InputMode::chordFollow;
    followIndex_.setVisible(chordFollow);
    followChannel_.setVisible(!chordFollow);

    // Base-timing controls are disabled while the Timing Source is Text Grid (S-SEQ-14).
    const bool baseTimingActive = parameters.timingSource == arpeggiator::TimingSource::baseTiming;
    for (auto* component : std::initializer_list<juce::Component*>{&baseTiming_, &subdivision_, &swing_, &stepCount_}) {
        component->setEnabled(baseTimingActive);
    }
    colorPicker_.setColour(laneColour);
    solo_.setToggleState(isSoloed, juce::dontSendNotification);
}

}  // namespace phu::plugin::editor
