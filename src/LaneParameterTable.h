#pragma once

#include "ParameterIds.h"
#include "arpeggiator/LaneConfiguration.h"
#include "arpeggiator/ParameterSnapshot.h"
#include "sequencing/Constants.h"
#include "sequencing/NoteValues.h"
#include "sequencing/sources/InputModeRegistry.h"
#include "sequencing/velocity/VelocityModeRegistry.h"

#include <array>
#include <cstddef>
#include <string_view>
#include <type_traits>
#include <utility>

// Single source of truth for the per-lane host parameters (M20/M22, spec S-SEQ-12, 20, 22.1).
// The APVTS layout, the realtime reader, the state serializer and the lane-state apply loop are
// all driven by this table. Adding a lane parameter means: add the field to LaneParameters and
// RawLaneParameterValues, add the LaneParameter enumerator, add ONE row below.
namespace phu::plugin::parameter_table {

using arpeggiator::LaneParameters;
using arpeggiator::RawLaneParameterValues;
using parameter_ids::LaneParameter;

enum class Kind : std::uint8_t { toggle, integer, choice };

// Names, persistence keys and size of a choice parameter's registry.
struct ChoiceSource {
    int (*count)() noexcept;
    std::string_view (*name)(int) noexcept;  // host display text
    std::string_view (*key)(int) noexcept;   // stable key written to plugin state (S-SEQ-20)
};

struct Descriptor {
    LaneParameter id;
    std::string_view suffix;       // host parameter ID suffix: "lane<N>_<suffix>"
    std::string_view displayName;  // host parameter name: "Lane <N> <displayName>"
    Kind kind;
    int minimum;                   // integer kinds; choices span 0..count-1
    int maximum;
    int RawLaneParameterValues::* raw;                  // slot in the realtime snapshot
    int (*get)(const LaneParameters&) noexcept;         // value as 0/1, integer or choice index
    void (*set)(LaneParameters&, int) noexcept;
    const ChoiceSource* choices;                        // choice kind only

    [[nodiscard]] int defaultValue() const noexcept { return get(LaneParameters{}); }
};

namespace detail {

template <const auto& Registry>
const ChoiceSource& registryChoices()
{
    static const ChoiceSource source{
        []() noexcept { return static_cast<int>(Registry.size()); },
        [](int i) noexcept { return Registry[static_cast<std::size_t>(i)].name; },
        [](int i) noexcept { return Registry[static_cast<std::size_t>(i)].persistenceKey; }};
    return source;
}

// The base timing registry has no separate persistence key: its display name is the key.
inline const ChoiceSource& baseTimingChoices()
{
    static const ChoiceSource source{
        []() noexcept { return static_cast<int>(sequencing::baseTimingRegistry().size()); },
        [](int i) noexcept { return sequencing::baseTimingRegistry()[static_cast<std::size_t>(i)].name; },
        [](int i) noexcept { return sequencing::baseTimingRegistry()[static_cast<std::size_t>(i)].name; }};
    return source;
}

template <auto Member>
using FieldType = std::remove_cvref_t<decltype(std::declval<LaneParameters&>().*Member)>;

template <auto Member>
Descriptor make(LaneParameter id, std::string_view suffix, std::string_view displayName, Kind kind, int minimum,
                int maximum, int RawLaneParameterValues::* raw, const ChoiceSource* choices)
{
    return Descriptor{
        id, suffix, displayName, kind, minimum, maximum, raw,
        [](const LaneParameters& lane) noexcept { return static_cast<int>(lane.*Member); },
        [](LaneParameters& lane, int value) noexcept { lane.*Member = static_cast<FieldType<Member>>(value); },
        choices};
}

}  // namespace detail

template <auto Member>
Descriptor toggle(LaneParameter id, std::string_view suffix, std::string_view displayName,
                  int RawLaneParameterValues::* raw)
{
    return detail::make<Member>(id, suffix, displayName, Kind::toggle, 0, 1, raw, nullptr);
}

template <auto Member>
Descriptor integer(LaneParameter id, std::string_view suffix, std::string_view displayName, int minimum, int maximum,
                   int RawLaneParameterValues::* raw)
{
    return detail::make<Member>(id, suffix, displayName, Kind::integer, minimum, maximum, raw, nullptr);
}

template <auto Member>
Descriptor choice(LaneParameter id, std::string_view suffix, std::string_view displayName,
                  const ChoiceSource& source, int RawLaneParameterValues::* raw)
{
    return detail::make<Member>(id, suffix, displayName, Kind::choice, 0, source.count() - 1, raw, &source);
}

// Row order == LaneParameter enumerator order == position in the host parameter list.
// Existing rows keep their position; new parameters are appended (D-SEQ-68).
[[nodiscard]] inline const std::array<Descriptor, parameter_ids::laneParameterCount>& table()
{
    using namespace sequencing::constants;
    using R = RawLaneParameterValues;
    using L = LaneParameters;
    static const std::array<Descriptor, parameter_ids::laneParameterCount> rows{{
        toggle<&L::mute>(LaneParameter::mute, "mute", "Mute", &R::mute),
        toggle<&L::latch>(LaneParameter::latch, "latch", "Latch", &R::latch),
        choice<&L::inputMode>(LaneParameter::inputMode, "inputMode", "Input Mode",
                              detail::registryChoices<sequencing::inputModeRegistry>(), &R::inputMode),
        integer<&L::followIndex>(LaneParameter::followIndex, "followIndex", "Follow Index", lanes::minimumFollowIndex,
                                 lanes::maximumFollowIndex, &R::followIndex),
        integer<&L::followChannel>(LaneParameter::followChannel, "followChannel", "Follow Channel", midi::firstChannel,
                                   midi::lastChannel, &R::followChannel),
        integer<&L::outputChannel>(LaneParameter::outputChannel, "outputChannel", "Output Channel", midi::firstChannel,
                                   midi::lastChannel, &R::outputChannel),
        integer<&L::transpose>(LaneParameter::transpose, "transpose", "Transpose", lanes::minimumTranspose,
                               lanes::maximumTranspose, &R::transpose),
        integer<&L::gatePercent>(LaneParameter::gate, "gate", "Gate", lanes::minimumGatePercent,
                                 lanes::maximumGatePercent, &R::gate),
        choice<&L::timingSource>(LaneParameter::timingSource, "timingSource", "Timing Source",
                                 detail::registryChoices<arpeggiator::timingSourceRegistry>(), &R::timingSource),
        choice<&L::baseTimingIndex>(LaneParameter::baseTiming, "baseTiming", "Base Timing",
                                    detail::baseTimingChoices(), &R::baseTiming),
        choice<&L::subdivision>(LaneParameter::subdivision, "subdivision", "Subdivision",
                                detail::registryChoices<sequencing::subdivisionRegistry>(), &R::subdivision),
        integer<&L::swingPercent>(LaneParameter::swing, "swing", "Swing", lanes::minimumSwingPercent,
                                  lanes::maximumSwingPercent, &R::swing),
        integer<&L::stepCount>(LaneParameter::stepCount, "stepCount", "Step Count", lanes::minimumStepCount,
                               lanes::maximumStepCount, &R::stepCount),
        choice<&L::velocityMode>(LaneParameter::velocityMode, "velocityMode", "Velocity Mode",
                                 detail::registryChoices<sequencing::velocityModeRegistry>(), &R::velocityMode),
        choice<&L::restartMode>(LaneParameter::restartMode, "restartMode", "Restart Mode",
                                detail::registryChoices<arpeggiator::restartModeRegistry>(), &R::restartMode),
        choice<&L::restartQuantize>(LaneParameter::restartQuantize, "restartQuantize", "Restart Quantize",
                                    detail::registryChoices<arpeggiator::restartQuantizeRegistry>(),
                                    &R::restartQuantize),
    }};
    return rows;
}

[[nodiscard]] inline const Descriptor& descriptor(LaneParameter parameter)
{
    return table()[static_cast<std::size_t>(parameter)];
}

// Adding a field to the snapshot without a table row (or vice versa) fails to compile.
static_assert(sizeof(RawLaneParameterValues) == parameter_ids::laneParameterCount * sizeof(int),
              "RawLaneParameterValues and parameter_table::table() must list the same parameters");

}  // namespace phu::plugin::parameter_table
