#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>

namespace phu::plugin::editor {

// Passive "Support development" link shown in the editor footer (sec. 14.1, REQ-14-23, REQ-14-24). [MT]
class SupportLink final : public juce::HyperlinkButton {
public:
    explicit SupportLink(std::function<void()> openDonation)
        : juce::HyperlinkButton(juce::String::fromUTF8("\xe2\x99\xa5 Support development"), juce::URL())
    {
        setJustificationType(juce::Justification::centredRight);
        onClick = std::move(openDonation);  // the URL stays empty, so the click only runs the callback
    }
};

}  // namespace phu::plugin::editor
