/*
    The colours ThemeReachTests cannot see.

    That test moves every role, re-renders the window, and fails if a shipped colour is
    still on screen -- which only catches a straggler that draws its colour in the state
    the test happens to find it in. The three state switches on a strip draw their lit
    colour only while they are lit, and the test's slots are all off, so a colour taken
    once at construction sat there unnoticed: changing Solo, Mute or Polarity in the
    theme editor moved nothing until the window was reopened.
*/
#include <ui/Lean.h>
#include <CelineUI/Theme.h>
#include <CelineUI/ThemePalette.h>

#include <catch2/catch_test_macros.hpp>

using namespace Celine;

namespace
{
    int pixelsOf (const juce::Image& image, juce::Colour wanted)
    {
        const juce::Image::BitmapData data (image, juce::Image::BitmapData::readOnly);
        int count = 0;

        for (int y = 0; y < image.getHeight(); ++y)
            for (int x = 0; x < image.getWidth(); ++x)
                // Near rather than equal: LEAN's rule is one pixel wide and its glyph is
                // antialiased, so few pixels land on the colour exactly.
                if (const auto c = data.getPixelColour (x, y);
                    std::abs (c.getRed() - wanted.getRed()) + std::abs (c.getGreen() - wanted.getGreen())
                        + std::abs (c.getBlue() - wanted.getBlue()) < 30)
                    ++count;

        return count;
    }
}

TEST_CASE ("A lit state pill follows the theme", "[theme]")
{
    const struct Restore { ~Restore() { Theme::palette().reset(); } } restore;

    juce::ScopedJuceInitialiser_GUI gui;

    Ui::Toggle solo { "Solo" };
    solo.setGlyph ("S");
    solo.setLitRole (Theme::Role::solo);
    solo.setBounds (0, 0, 28, 22);
    solo.setToggleState (true, juce::dontSendNotification);

    INFO ("lit, its rule should be the shipped Solo colour");
    REQUIRE (pixelsOf (solo.createComponentSnapshot (solo.getLocalBounds(), false, 2.0f),
                       Theme::solo()) > 40);

    Theme::palette().set (Theme::Role::solo, juce::Colour (0xff20c020));
    Theme::palette().sendSynchronousChangeMessage();

    const auto after = solo.createComponentSnapshot (solo.getLocalBounds(), false, 2.0f);

    CHECK (pixelsOf (after, juce::Colour (0xff20c020)) > 40);
    CHECK (pixelsOf (after, juce::Colour (0xffe3d27a)) == 0);
}
