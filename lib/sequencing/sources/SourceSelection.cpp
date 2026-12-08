#include "SourceSelection.h"
#include "InputModeRegistry.h"
#include "../HeldNoteTracker.h"
#include "../Constants.h"

namespace phu::sequencing {

std::optional<SourceNote> selectSource(const HeldNoteTracker& tracker, const SourceSelector& selector) noexcept {
    // Clamp inputMode to valid range [0, inputModeCount-1]
    const int modeIndex = (selector.inputMode < static_cast<InputMode>(0))
        ? 0
        : (selector.inputMode >= static_cast<InputMode>(inputModeCount))
        ? inputModeCount - 1
        : static_cast<int>(selector.inputMode);

    // Registry lookup (no switch)
    return inputModeRegistry[modeIndex].select(tracker, selector);
}

std::bitset<constants::midi::pitchCount> selectSourcePitches(
    const HeldNoteTracker& tracker, const SourceSelector& selector) noexcept {
    const int channel = selector.inputMode == InputMode::channel
        ? selector.followChannel
        : selector.chordInputChannel;
    std::bitset<constants::midi::pitchCount> pitches;
    for (int pitch = 0; pitch < constants::midi::pitchCount; ++pitch) {
        if (tracker.isHeld(channel, pitch)) {
            pitches.set(static_cast<std::size_t>(pitch));
        }
    }
    return pitches;
}

}  // namespace phu::sequencing
