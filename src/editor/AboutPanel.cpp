#include "editor/AboutPanel.h"

#include "editor/EditorLayout.h"
#include "editor/EditorLookAndFeel.h"

namespace phu::plugin::editor {

namespace {
juce::String versionText()
{
#ifdef JucePlugin_VersionString
    return JucePlugin_VersionString;
#else
    return "dev";
#endif
}
}  // namespace

AboutPanel::AboutPanel(std::function<void()> openDonation)
{
    title_.setText("phu-sequential " + versionText(), juce::dontSendNotification);
    title_.setFont(juce::FontOptions(20.0f, juce::Font::bold));
    title_.setJustificationType(juce::Justification::centred);
    thanks_.setText("phu-sequential is donationware: every feature is free to use. If it helps your music, "
                    "please consider supporting its development. Thank you!",
                    juce::dontSendNotification);
    thanks_.setJustificationType(juce::Justification::centred);
    donate_.onClick = std::move(openDonation);
    close_.onClick = [this] { setVisible(false); };
    setWantsKeyboardFocus(true);
    for (auto* component : {static_cast<juce::Component*>(&title_), static_cast<juce::Component*>(&thanks_),
                            static_cast<juce::Component*>(&donate_), static_cast<juce::Component*>(&close_)}) {
        addAndMakeVisible(*component);
    }
}

void AboutPanel::paint(juce::Graphics& g)
{
    g.setColour(EditorLookAndFeel::panel());
    g.fillRoundedRectangle(getLocalBounds().toFloat(), 6.0f);
    g.setColour(EditorLookAndFeel::neutralStep());
    g.drawRoundedRectangle(getLocalBounds().toFloat().reduced(0.5f), 6.0f, 1.0f);
}

void AboutPanel::resized()
{
    auto area = getLocalBounds().reduced(layout::margin * 2);
    title_.setBounds(area.removeFromTop(layout::controlHeight * 2));
    auto buttons = area.removeFromBottom(layout::controlHeight);
    donate_.setBounds(buttons.removeFromLeft(layout::aboutPanelButtonWidth));
    close_.setBounds(buttons.removeFromRight(layout::aboutPanelButtonWidth));
    thanks_.setBounds(area);
}

bool AboutPanel::keyPressed(const juce::KeyPress& key)
{
    if (key == juce::KeyPress::escapeKey) {
        setVisible(false);
        return true;
    }
    return false;
}

}  // namespace phu::plugin::editor
