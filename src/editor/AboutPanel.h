#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>

namespace phu::plugin::editor {

// Non-modal overlay with plugin name, version, thank-you text and a Donate button (S-SEQ-1401, REQ-SEQ-140026..REQ-SEQ-140028). [MT]
class AboutPanel final : public juce::Component {
public:
    explicit AboutPanel(std::function<void()> openDonation);

    void paint(juce::Graphics&) override;
    void resized() override;
    bool keyPressed(const juce::KeyPress&) override;  // Escape closes the panel

private:
    juce::Label title_;
    juce::Label thanks_;
    juce::TextButton donate_{"Donate"};
    juce::TextButton close_{"Close"};
};

}  // namespace phu::plugin::editor
