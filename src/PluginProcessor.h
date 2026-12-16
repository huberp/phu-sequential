#pragma once

#include "BlockEngine.h"
#include "HostTrace.h"
#include "LaneEditHistory.h"
#include "LaneSoloState.h"
#include "ParameterReader.h"
#include "PatternStore.h"
#include "PresetManager.h"
#include "sequencing/Constants.h"

#include <juce_audio_processors/juce_audio_processors.h>

#ifndef PHU_HOST_TRACE
#define PHU_HOST_TRACE 0  // set by the CMake option PHU_ENABLE_HOST_TRACE (M28)
#endif

#include <array>
#include <atomic>
#include <cstddef>
#include <memory>

class PluginProcessor : public juce::AudioProcessor
{
public:
    PluginProcessor();
    ~PluginProcessor() override;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;

    // [RT]
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    // [RT]
    void processBlockBypassed(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using juce::AudioProcessor::processBlock;
    using juce::AudioProcessor::processBlockBypassed;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override;

    const juce::String getName() const override;

    bool acceptsMidi() const override;
    bool producesMidi() const override;
    bool isMidiEffect() const override;
    double getTailLengthSeconds() const override;

    int getNumPrograms() override;
    int getCurrentProgram() override;
    void setCurrentProgram(int index) override;
    const juce::String getProgramName(int index) override;
    void changeProgramName(int index, const juce::String& newName) override;

    juce::AudioProcessorParameter* getBypassParameter() const override;
    juce::AudioProcessorValueTreeState& parameters() noexcept { return parameters_; }
    phu::plugin::PatternStore& patternStore() noexcept { return patternStore_; }
    phu::plugin::PresetManager& presetManager() noexcept { return presetManager_; }
    phu::plugin::LaneEditHistory& laneEditHistory() noexcept { return laneEditHistory_; }
    // Applies a lane's solo-button click to the transient solo set (spec S-SEQ-407).
    void soloButtonClicked(int laneIndex, bool soloOnly) noexcept { laneSoloState_.click(laneIndex, soloOnly); }
    // Returns the current transient solo set for the editor.
    [[nodiscard]] phu::plugin::LaneSoloState::Mask soloMask() const noexcept { return laneSoloState_.mask(); }

    // Wait-free playback position for the editor: step index currently sounding in the lane, -1 if not running.
    [[nodiscard]] int currentStepIndex(int laneIndex) const noexcept;

    void getStateInformation(juce::MemoryBlock& destData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

private:
    juce::AudioProcessorValueTreeState parameters_;
    phu::plugin::ParameterReader parameterReader_;
    phu::plugin::PatternStore patternStore_;
    phu::plugin::LaneEditHistory laneEditHistory_;
    phu::plugin::PresetManager presetManager_;
    phu::plugin::LaneSoloState laneSoloState_;
    phu::plugin::BlockEngine engine_;
    std::array<std::atomic<int>, phu::sequencing::constants::lanes::laneCount> currentStepIndex_{};
    double sampleRate_ = 44100.0;

    void processInternal(juce::AudioBuffer<float>&, juce::MidiBuffer&, bool bypassed);

#if PHU_HOST_TRACE
    // M28 (D-SEQ-61): debug host trace, only in builds with PHU_ENABLE_HOST_TRACE=ON. Recorder before writer
    // (the writer drains the recorder in its destructor).
    static constexpr std::size_t hostTraceCapacityRecords = 1u << 16;
    static constexpr int hostTraceFlushIntervalMilliseconds = 250;
    std::unique_ptr<phu::plugin::HostTraceRecorder> hostTrace_;
    std::unique_ptr<phu::plugin::HostTraceFileWriter> hostTraceWriter_;
#endif

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PluginProcessor)
};
