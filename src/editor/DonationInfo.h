#pragma once

#include "sequencing/Constants.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <string>

namespace phu::plugin::editor {

// Opens the DonationUrl in the default web browser (sec. 14.1, REQ-14-24, REQ-14-28). [MT] only, never called from
// the audio thread (REQ-14-31).
inline void openDonationPage()
{
    juce::URL(juce::String(std::string(sequencing::constants::donation::url))).launchInDefaultBrowser();
}

}  // namespace phu::plugin::editor
