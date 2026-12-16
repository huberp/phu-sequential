#include "ParameterReader.h"
#include "LaneParameterTable.h"

#include <cmath>

namespace phu::plugin {

namespace {

std::atomic<float>* rawValue(juce::AudioProcessorValueTreeState& apvts, const juce::String& id)
{
    auto* value = apvts.getRawParameterValue(id);
    jassert(value != nullptr);
    return value;
}

int load(const std::atomic<float>* value) noexcept
{
    const float raw = value->load(std::memory_order_relaxed);
    return std::isfinite(raw) ? static_cast<int>(std::lround(raw)) : 0;
}

} // namespace

ParameterReader::ParameterReader(juce::AudioProcessorValueTreeState& apvts)
{
    thru_ = rawValue(apvts, juce::String(parameter_ids::thru.data()));
    consume_ = rawValue(apvts, juce::String(parameter_ids::consume.data()));
    chordInputChannel_ = rawValue(apvts, juce::String(parameter_ids::chordInputChannel.data()));
    for (int lane = 0; lane < sequencing::constants::lanes::laneCount; ++lane) {
        for (int p = 0; p < parameter_ids::laneParameterCount; ++p) {
            lanes_[static_cast<std::size_t>(lane)][static_cast<std::size_t>(p)] =
                rawValue(apvts, parameter_ids::laneParameterId(lane, static_cast<parameter_ids::LaneParameter>(p)));
        }
    }
}

arpeggiator::ParameterSnapshot ParameterReader::read(std::uint32_t soloMask) const noexcept
{
    arpeggiator::ParameterSnapshot snapshot;
    snapshot.thru = load(thru_);
    snapshot.consume = load(consume_);
    snapshot.chordInputChannel = load(chordInputChannel_);
    constexpr auto validLaneMask =
        (std::uint32_t{1} << sequencing::constants::lanes::laneCount) - std::uint32_t{1};
    soloMask &= validLaneMask;
    for (std::size_t lane = 0; lane < lanes_.size(); ++lane) {
        const auto& p = lanes_[lane];
        auto& raw = snapshot.lanes[lane];
        const auto laneBit = std::uint32_t{1} << lane;
        for (const auto& row : parameter_table::table()) {
            raw.*(row.raw) = load(p[static_cast<std::size_t>(row.id)]);
        }
        raw.mute = raw.mute != 0 || (soloMask != 0 && (soloMask & laneBit) == 0);  // solo overlay (S-SEQ-407)
    }
    return snapshot;
}

} // namespace phu::plugin
