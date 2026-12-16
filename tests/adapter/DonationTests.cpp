#include <catch2/catch_test_macros.hpp>

#include "editor/AboutPanel.h"
#include "editor/SupportLink.h"
#include "sequencing/Constants.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <string>

// Donation support (S-SEQ-1401): SupportLink, AboutPanel, DonationUrl.

using namespace phu::plugin::editor;

TEST_CASE("REQ-SEQ-140022: DonationUrl is a single non-empty https constant", "[donation][REQ-SEQ-140022]")
{
    const auto donation_url = static_cast<std::string>(phu::sequencing::constants::donation::url);
    REQUIRE(donation_url.rfind("https://", 0) == 0);
}

TEST_CASE("REQ-SEQ-140024: SupportLink click opens the donation page once", "[donation][REQ-SEQ-140024]")
{
    juce::ScopedJuceInitialiser_GUI gui;
    int opened = 0;
    SupportLink link([&] { ++opened; });
    REQUIRE(link.onClick != nullptr);
    link.onClick();
    REQUIRE(opened == 1);
}

TEST_CASE("REQ-SEQ-140026/REQ-SEQ-140028: AboutPanel is non-modal, Donate opens the page, Close hides", "[donation][REQ-SEQ-140026][REQ-SEQ-140028]")
{
    juce::ScopedJuceInitialiser_GUI gui;
    int opened = 0;
    AboutPanel panel([&] { ++opened; });
    panel.setSize(380, 220);
    panel.setVisible(true);
    REQUIRE_FALSE(panel.isCurrentlyModal());

    for (auto* child : panel.getChildren()) {
        if (auto* button = dynamic_cast<juce::TextButton*>(child)) {
            if (button->getButtonText() == "Donate") {
                button->onClick();
            }
        }
    }
    REQUIRE(opened == 1);
    REQUIRE(panel.isVisible());

    REQUIRE(panel.keyPressed(juce::KeyPress(juce::KeyPress::escapeKey)));
    REQUIRE_FALSE(panel.isVisible());
}
