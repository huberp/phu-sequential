#include "editor/RandomGridPanel.h"

#include "sequencing/NoteValues.h"

#include <random>
#include <string>

namespace phu::plugin::editor {

namespace {

using sequencing::Subdivision;

constexpr double maximumSeed = 4294967295.0;

juce::String reasonText(sequencing::RandomGridFailure failure)
{
    switch (failure) {
    case sequencing::RandomGridFailure::entryCountOutOfRange: return "Entry count must be 1 to 64.";
    case sequencing::RandomGridFailure::noAllowedValue: return "Select at least one note value.";
    case sequencing::RandomGridFailure::lengthNotReachable: return "No grid with these values fills the length.";
    case sequencing::RandomGridFailure::none: break;
    }
    return {};
}

juce::String valueText(int denominator, Subdivision subdivision)
{
    const char suffix = sequencing::subdivisionRegistry[static_cast<std::size_t>(subdivision)].textGridSuffix;
    return "1/" + juce::String(denominator) + (suffix == '\0' ? juce::String() : juce::String::charToString(suffix));
}

}  // namespace

RandomGridPanel::RandomGridPanel(ApplyHandler onApply) : onApply_(std::move(onApply))
{
    title_.setText("Random grid", juce::dontSendNotification);
    title_.setFont(juce::FontOptions(14.0f, juce::Font::bold));
    targetLabel_.setText("Length", juce::dontSendNotification);
    entryLabel_.setText("Entries", juce::dontSendNotification);
    seedLabel_.setText("Seed", juce::dontSendNotification);
    target_.setName("Random grid length");

    // 4/1 and 2/1, then every note value of the text grid (spec 5.2); the default is 1/1.
    const auto whole = sequencing::constants::timing::ticksPerWholeNote;
    int id = 1;
    int defaultId = 0;
    const auto addTarget = [&](const juce::String& text, sequencing::TickCount ticks) {
        targetTicks_[static_cast<std::size_t>(id - 1)] = ticks;
        target_.addItem(text, id);
        if (text == "1/1") {
            defaultId = id;
        }
        ++id;
    };
    addTarget("4/1", whole * 4);
    addTarget("2/1", whole * 2);
    for (std::size_t d = 0; d < sequencing::randomGridDenominatorCount; ++d) {
        for (int s = 0; s < sequencing::subdivisionCount; ++s) {
            const auto subdivision = static_cast<Subdivision>(s);
            const int denominator = sequencing::constants::timing::textGridDenominators[d];
            addTarget(valueText(denominator, subdivision), sequencing::noteLengthTicks({denominator, subdivision}));
        }
    }
    target_.setSelectedId(defaultId, juce::dontSendNotification);
    target_.onChange = [this] { refresh(); };

    entryCount_.setName("Random grid entries");
    entryCount_.setSliderStyle(juce::Slider::LinearBar);
    entryCount_.setRange(1, sequencing::constants::timing::textGridMaximumEntries, 1);
    entryCount_.setNumDecimalPlacesToDisplay(0);
    entryCount_.setValue(8, juce::dontSendNotification);
    entryCount_.onValueChange = [this] { refresh(); };

    seed_.setName("Random grid seed");
    seed_.setSliderStyle(juce::Slider::LinearBar);
    seed_.setRange(0, maximumSeed, 1);
    seed_.setNumDecimalPlacesToDisplay(0);
    seed_.setValue(static_cast<double>(std::random_device{}()), juce::dontSendNotification);

    for (std::size_t d = 0; d < sequencing::randomGridDenominatorCount; ++d) {
        denominatorLabels_[d].setText("1/" + juce::String(sequencing::constants::timing::textGridDenominators[d]),
                                      juce::dontSendNotification);
        addAndMakeVisible(denominatorLabels_[d]);
        for (int s = 0; s < sequencing::subdivisionCount; ++s) {
            auto& toggle = allowed_[sequencing::randomGridValueIndex(d, static_cast<Subdivision>(s))];
            toggle.setName(valueText(sequencing::constants::timing::textGridDenominators[d], static_cast<Subdivision>(s)));
            toggle.setToggleState(s == static_cast<int>(Subdivision::straight), juce::dontSendNotification);
            toggle.onClick = [this] { refresh(); };
            addAndMakeVisible(toggle);
        }
    }
    for (int s = 0; s < sequencing::subdivisionCount; ++s) {
        subdivisionLabels_[static_cast<std::size_t>(s)].setText(
            sequencing::subdivisionRegistry[static_cast<std::size_t>(s)].name.data(), juce::dontSendNotification);
        subdivisionLabels_[static_cast<std::size_t>(s)].setJustificationType(juce::Justification::centred);
        addAndMakeVisible(subdivisionLabels_[static_cast<std::size_t>(s)]);
    }

    status_.setColour(juce::Label::textColourId, juce::Colour(0xffe05050));
    apply_.onClick = [this] {
        onApply_(parameters());
        if (auto* box = findParentComponentOfClass<juce::CallOutBox>()) {
            box->dismiss();
        }
    };

    for (auto* component : std::initializer_list<juce::Component*>{&title_, &targetLabel_, &target_, &entryLabel_,
                                                                   &entryCount_, &seedLabel_, &seed_, &status_, &apply_}) {
        addAndMakeVisible(*component);
    }
    setSize(300, 40 + 3 * 28 + 24 + 8 * 24 + 28 + 36);
    refresh();
}

sequencing::RandomGridParameters RandomGridPanel::parameters() const
{
    sequencing::RandomGridParameters result;
    result.targetTicks = targetTicks_[static_cast<std::size_t>(target_.getSelectedId() - 1)];
    result.entryCount = static_cast<int>(entryCount_.getValue());
    result.seed = static_cast<std::uint32_t>(seed_.getValue());
    for (std::size_t i = 0; i < valueCount; ++i) {
        result.allowed.set(i, allowed_[i].getToggleState());
    }
    return result;
}

void RandomGridPanel::refresh()
{
    const auto failure = sequencing::checkRandomGrid(parameters());
    status_.setText(reasonText(failure), juce::dontSendNotification);
    apply_.setEnabled(failure == sequencing::RandomGridFailure::none);
}

void RandomGridPanel::resized()
{
    auto area = getLocalBounds().reduced(8);
    title_.setBounds(area.removeFromTop(24));
    for (auto [label, control] : {std::pair<juce::Component*, juce::Component*>{&targetLabel_, &target_},
                                  {&entryLabel_, &entryCount_}, {&seedLabel_, &seed_}}) {
        auto line = area.removeFromTop(28);
        label->setBounds(line.removeFromLeft(70));
        control->setBounds(line.reduced(0, 2));
    }
    auto header = area.removeFromTop(24);
    header.removeFromLeft(70);
    const int column = header.getWidth() / sequencing::subdivisionCount;
    for (auto& label : subdivisionLabels_) {
        label.setBounds(header.removeFromLeft(column));
    }
    for (std::size_t d = 0; d < sequencing::randomGridDenominatorCount; ++d) {
        auto line = area.removeFromTop(24);
        denominatorLabels_[d].setBounds(line.removeFromLeft(70));
        for (int s = 0; s < sequencing::subdivisionCount; ++s) {
            allowed_[sequencing::randomGridValueIndex(d, static_cast<Subdivision>(s))].setBounds(line.removeFromLeft(column));
        }
    }
    status_.setBounds(area.removeFromTop(28));
    apply_.setBounds(area.removeFromBottom(26).removeFromRight(80));
}

}  // namespace phu::plugin::editor
