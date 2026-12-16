#pragma once

#include "sequencing/Constants.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <string>

namespace phu::plugin::editor {

// Opens the DonationUrl in the default web browser (S-SEQ-1401, REQ-SEQ-140024, REQ-SEQ-140028). [MT] only, never called from
// the audio thread (REQ-SEQ-140031).
inline void openDonationPage()
{
    juce::URL(juce::String(std::string(sequencing::constants::donation::url))).launchInDefaultBrowser();
}

}  // namespace phu::plugin::editor
