#include "ParameterLayout.h"
#include "LaneParameterTable.h"
#include "ParameterIds.h"
#include "arpeggiator/LaneConfiguration.h"
#include "sequencing/Constants.h"

#include <memory>

namespace phu::plugin {

namespace {

using juce::AudioParameterBool;
using juce::AudioParameterChoice;
using juce::AudioParameterInt;
using juce::ParameterID;
using namespace sequencing::constants;

ParameterID makeId(const juce::String& id)
{
    return ParameterID{id, parameter_ids::parameterVersionHint};
}

juce::StringArray choiceNames(const parameter_table::ChoiceSource& source)
{
    juce::StringArray names;
    for (int i = 0; i < source.count(); ++i) {
        names.add(juce::String(source.name(i).data()));
    }
    return names;
}

// One host parameter per descriptor row; ranges and defaults come from the table (S-SEQ-12, 20).
void addLaneParameters(juce::AudioProcessorValueTreeState::ParameterLayout& layout, int lane)
{
    for (const auto& row : parameter_table::table()) {
        const auto id = makeId(parameter_ids::laneParameterId(lane, row.id));
        const auto name = parameter_ids::laneParameterName(lane, row.id);
        switch (row.kind) {
            case parameter_table::Kind::toggle:
                layout.add(std::make_unique<AudioParameterBool>(id, name, row.defaultValue() != 0));
                break;
            case parameter_table::Kind::integer:
                layout.add(std::make_unique<AudioParameterInt>(id, name, row.minimum, row.maximum,
                                                               row.defaultValue()));
                break;
            case parameter_table::Kind::choice:
                layout.add(std::make_unique<AudioParameterChoice>(id, name, choiceNames(*row.choices),
                                                                  row.defaultValue()));
                break;
        }
    }
}

} // namespace

juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    const arpeggiator::GlobalParameters defaults{};

    layout.add(std::make_unique<AudioParameterBool>(
        makeId(juce::String(parameter_ids::thru.data())), "Thru", defaults.thru));
    layout.add(std::make_unique<AudioParameterBool>(
        makeId(juce::String(parameter_ids::consume.data())), "Consume", defaults.consume));
    layout.add(std::make_unique<AudioParameterInt>(
        makeId(juce::String(parameter_ids::chordInputChannel.data())), "Chord Input Channel",
        midi::firstChannel, midi::lastChannel, defaults.chordInputChannel));

    for (int lane = 0; lane < lanes::laneCount; ++lane) {
        addLaneParameters(layout, lane);
    }

    layout.add(std::make_unique<AudioParameterBool>(
        makeId(juce::String(parameter_ids::bypass.data())), "Bypass", false));
    return layout;
}

} // namespace phu::plugin
