#include "helpers/test_helpers.h"

#include <PluginEditor.h>
#include <PluginProcessor.h>
#include <ui/AnalyserGraph.h>
#include <ui/BlendPad.h>
#include <ui/CabinetDropZone.h>
#include <ui/IrStripControl.h>
#include <ui/LibraryPanel.h>
#include <ui/RoutingSelector.h>
#include <CelineUI/Theme.h>

#include <catch2/catch_test_macros.hpp>

/*
    The window, rendered and then counted.

    "The four traces are drawn in the four colours" is the whole promise of this
    interface, and it is exactly the kind of promise that breaks quietly: a trace that
    stops being fed still leaves a graph that looks like a graph. Counting coloured
    pixels in the picture turns that from something somebody has to notice into
    something the build notices.
*/

namespace
{
    /** The editor's UI lives on a single scaled Canvas child (matching PHONICS). */
    juce::Component& contentOf (juce::Component& editor)
    {
        for (auto* child : editor.getChildren())
            if (child->getNumChildComponents() > 0 && dynamic_cast<juce::TooltipWindow*> (child) == nullptr)
                return *child;

        return editor;
    }

    juce::File writeCabinet (const juce::File& directory, const juce::String& name,
                             float brightness, int lengthSamples, int preDelay)
    {
        juce::AudioBuffer<float> buffer (1, lengthSamples);
        buffer.clear();

        juce::Random random { (int) name.hashCode() };

        // Something cabinet-shaped: a transient, a decay, and a roll-off whose corner
        // differs per cabinet so the four traces are visibly different from each other.
        auto state = 0.0f;

        for (int i = preDelay; i < lengthSamples; ++i)
        {
            const auto t = (float) (i - preDelay) / (float) lengthSamples;
            const auto envelope = std::exp (-18.0f * t);
            const auto excitation = (i == preDelay ? 1.0f : (random.nextFloat() * 2.0f - 1.0f)) * envelope;

            state += brightness * (excitation - state);
            buffer.setSample (0, i, state);
        }

        buffer.applyGain (0.9f / juce::jmax (1.0e-6f, buffer.getMagnitude (0, lengthSamples)));

        const auto file = directory.getChildFile (name + ".wav");
        file.deleteFile();

        juce::WavAudioFormat format;
        std::unique_ptr<juce::OutputStream> stream (file.createOutputStream());

        const auto writer = format.createWriterFor (stream, juce::AudioFormatWriterOptions()
                                                                .withSampleRate (48000.0)
                                                                .withNumChannels (1)
                                                                .withBitsPerSample (24));

        writer->writeFromAudioSampleBuffer (buffer, 0, lengthSamples);
        return file;
    }

    /** Roughly how many pixels of the image are the given hue.

        Compared by hue rather than by exact value because a trace is drawn over a wash
        of the other three and antialiased against the grid, so almost none of its
        pixels are the colour it was asked for -- but all of them are still that hue. */
    int countHue (const juce::Image& image, juce::Colour wanted, juce::Rectangle<int> area)
    {
        auto found = 0;

        for (int y = area.getY(); y < area.getBottom(); ++y)
            for (int x = area.getX(); x < area.getRight(); ++x)
            {
                const auto pixel = image.getPixelAt (x, y);

                if (pixel.getSaturation() < 0.25f || pixel.getBrightness() < 0.25f)
                    continue;

                auto difference = std::abs (pixel.getHue() - wanted.getHue());
                difference = juce::jmin (difference, 1.0f - difference);

                if (difference < 0.04f)
                    ++found;
            }

        return found;
    }

    /** Bright pixels with no colour in them, which on this plot is the mix curve and
        nothing else. countHue cannot be used for it: that skips anything under a
        quarter saturated, and the whole point of drawing the blend in the interface's
        own ink is that it has no hue to be confused with a cabinet's. */
    int countPale (const juce::Image& image, juce::Rectangle<int> area)
    {
        auto found = 0;

        for (int y = area.getY(); y < area.getBottom(); ++y)
            for (int x = area.getX(); x < area.getRight(); ++x)
            {
                const auto pixel = image.getPixelAt (x, y);

                if (pixel.getBrightness() > 0.75f && pixel.getSaturation() < 0.15f)
                    ++found;
            }

        return found;
    }

    struct LoadedEditor
    {
        LoadedEditor()
        {
            directory = temporary.getFile().getParentDirectory();

            files = { writeCabinet (directory, "GALLERY test cab 1", 0.30f, 4800, 0),
                      writeCabinet (directory, "GALLERY test cab 2", 0.16f, 4800, 12),
                      writeCabinet (directory, "GALLERY test cab 3", 0.42f, 3600, 40),
                      writeCabinet (directory, "GALLERY test cab 4", 0.10f, 5200, 74) };

            plugin.prepareToPlay (48000.0, 512);

            for (int slot = 0; slot < ParamID::numSlots; ++slot)
                REQUIRE (plugin.loadImpulseResponse (slot, files[(size_t) slot]).wasOk());

            editor = plugin.createEditorAndMakeActive();
            REQUIRE (editor != nullptr);

            editor->setSize (1400, (int) (1400.0 / 2.1));
            pump();
        }

        ~LoadedEditor()
        {
            plugin.editorBeingDeleted (editor);
            delete editor;

            for (const auto& file : files)
                file.deleteFile();
        }

        /** The displays are fed by a timer, so without a loop to run it the picture
            would be of an empty graph. */
        void pump() { juce::MessageManager::getInstance()->runDispatchLoopUntil (250); }

        juce::Image render() const
        {
            return editor->createComponentSnapshot (editor->getLocalBounds(), true, 1.0f);
        }

        Celine::AnalyserGraph& graph() const
        {
            for (auto* child : contentOf (*editor).getChildren())
                if (auto* found = dynamic_cast<Celine::AnalyserGraph*> (child))
                    return *found;

            FAIL ("the editor has no graph");
            std::terminate();
        }

        /** The part of the graph where traces live, and nothing else does.

            Not simply the graph's bounds. The heading row and the switches in the
            plot's top corner are drawn in colours that are not a cabinet's, but any
            accent or lit rule there is close enough in hue to one of the four to be
            counted -- a test that passes for the wrong reason, and then fails to fail
            when a trace really does go missing. Hence trimming the top past them. */
        juce::Rectangle<int> plotArea() const
        {
            return graph().getBounds()
                .withTrimmedTop (Celine::AnalyserGraph::headingHeight + 80)
                .withTrimmedBottom (30)
                .reduced (50, 0);
        }

        /** Puts the spectrum into split mode, where the four cabinets are drawn
            separately. The default is the one curve they add up to, which is what
            somebody blending is listening to -- so the per-cabinet traces have to be
            asked for before they can be counted. */
        void split()
        {
            for (auto* child : graph().getChildren())
                if (auto* button = dynamic_cast<juce::Button*> (child))
                    if (button->getName() == "SPLIT")
                        button->setToggleState (true, juce::sendNotificationSync);
        }

        juce::TemporaryFile temporary;
        juce::File directory;
        std::array<juce::File, (size_t) ParamID::numSlots> files;

        PluginProcessor plugin;
        juce::AudioProcessorEditor* editor = nullptr;
    };
}

//==============================================================================
TEST_CASE ("Every loaded cabinet is drawn, in its own colour", "[ui][graph]")
{
    LoadedEditor loaded;
    loaded.split();

    for (const auto view : { 0, 1 })
    {
        // Both tabs, because the two displays are fed by separate code paths and
        // either can stop drawing without the other noticing.
        loaded.graph().setView (view == 0 ? Celine::AnalyserGraph::View::spectrum
                                          : Celine::AnalyserGraph::View::waveform);

        loaded.pump();

        const auto image = loaded.render();
        const auto area = loaded.plotArea();

        for (int slot = 0; slot < ParamID::numSlots; ++slot)
        {
            INFO ("view " << view << ", slot " << slot);
            CHECK (countHue (image, Celine::Theme::irSlot (slot), area) > 200);
        }
    }
}

TEST_CASE ("A cabinet that is not loaded is not drawn", "[ui][graph]")
{
    // The other half of the promise: an empty slot has to leave the graph alone rather
    // than drawing a flat line along the floor, which would read as a cabinet with no
    // top end rather than as no cabinet.
    LoadedEditor loaded;
    loaded.split();

    loaded.plugin.unloadImpulseResponse (2);
    loaded.pump();

    const auto image = loaded.render();
    const auto area = loaded.plotArea();

    CHECK (countHue (image, Celine::Theme::irSlot (2), area) < 60);
    CHECK (countHue (image, Celine::Theme::irSlot (0), area) > 200);
}

TEST_CASE ("The spectrum draws the blend by default", "[ui][graph]")
{
    // What somebody moving the pad is listening to is the sum, so that is what the
    // graph shows until they ask for the workings. Drawn in the interface's own ink,
    // which is the one colour on that plot that is not a cabinet.
    LoadedEditor loaded;
    loaded.pump();

    const auto image = loaded.render();
    const auto area = loaded.plotArea();

    CHECK (countPale (image, area) > 200);

    // ...and the four are not drawn until Split is pressed, or the graph would be
    // answering both questions at once and neither of them clearly.
    for (int slot = 0; slot < ParamID::numSlots; ++slot)
    {
        INFO ("slot " << slot);
        CHECK (countHue (image, Celine::Theme::irSlot (slot), area) < 60);
    }
}

TEST_CASE ("The four cabinet rows run the graph's width, one under another", "[ui][layout]")
{
    // A row per cabinet, as PHONICS lists its microphones: each exactly as wide as the
    // graph above them, so the columns line up with each other and the table with the
    // plot, and stacked in slot order without overlapping.
    LoadedEditor loaded;

    std::vector<juce::Rectangle<int>> rows;
    juce::Rectangle<int> graph;

    for (auto* child : contentOf (*loaded.editor).getChildren())
    {
        if (auto* strip = dynamic_cast<Celine::IrStripControl*> (child))
            rows.push_back (strip->getBounds());

        if (auto* analyser = dynamic_cast<Celine::AnalyserGraph*> (child))
            graph = analyser->getBounds();
    }

    REQUIRE (rows.size() == (size_t) ParamID::numSlots);
    REQUIRE_FALSE (graph.isEmpty());

    for (size_t i = 0; i < rows.size(); ++i)
    {
        INFO ("row " << i);
        CHECK (rows[i].getX() == graph.getX());
        CHECK (rows[i].getWidth() == graph.getWidth());
        CHECK (rows[i].getY() >= graph.getBottom());

        if (i > 0)
            CHECK (rows[i].getY() >= rows[i - 1].getBottom());
    }
}

TEST_CASE ("The blend pad is square", "[ui][layout]")
{
    // Not decoration. The two axes are the same kind of quantity, so a dot two thirds
    // of the way across has to mean what a dot two thirds of the way up does --
    // stretched into a rectangle the pad would read as one axis being finer than the
    // other, which is exactly the thing it is not.
    LoadedEditor loaded;

    juce::Rectangle<int> pad;

    for (auto* child : contentOf (*loaded.editor).getChildren())
        if (auto* found = dynamic_cast<Celine::BlendPad*> (child))
            pad = found->getBounds();

    REQUIRE_FALSE (pad.isEmpty());

    INFO ("pad " << pad.getWidth() << " x " << pad.getHeight());
    CHECK (std::abs (pad.getWidth() - pad.getHeight()) <= 1);
}

TEST_CASE ("The library and the pad share one column", "[ui][layout]")
{
    // The left-hand column, with the library above and the pad below it. Two panels
    // that are meant to be one column: separate proportions of the window would agree
    // on paper and drift by a few pixels at every size the window can actually be.
    LoadedEditor loaded;

    juce::Rectangle<int> panel, pad;

    for (auto* child : contentOf (*loaded.editor).getChildren())
    {
        if (auto* library = dynamic_cast<Celine::LibraryPanel*> (child))
            panel = library->getBounds();

        if (auto* found = dynamic_cast<Celine::BlendPad*> (child))
            pad = found->getBounds();
    }

    REQUIRE_FALSE (panel.isEmpty());
    REQUIRE_FALSE (pad.isEmpty());

    CHECK (panel.getX() == pad.getX());
    CHECK (panel.getRight() == pad.getRight());

    INFO ("library bottom " << panel.getBottom() << ", pad top " << pad.getY());
    CHECK (pad.getY() >= panel.getBottom());
}

TEST_CASE ("Nothing in a strip is laid out on top of anything else", "[ui][layout]")
{
    // The failure a proportional layout invites at its smallest size: two controls
    // given the same pixels, which draws as one of them having vanished.
    LoadedEditor loaded;

    loaded.editor->setSize (1240, (int) (1240.0 / 2.1));
    loaded.pump();

    for (auto* child : contentOf (*loaded.editor).getChildren())
    {
        auto* strip = dynamic_cast<Celine::IrStripControl*> (child);

        if (strip == nullptr)
            continue;

        const auto& children = strip->getChildren();

        for (int a = 0; a < children.size(); ++a)
            for (int b = a + 1; b < children.size(); ++b)
            {
                const auto first = children[a]->getBounds();
                const auto second = children[b]->getBounds();

                INFO (children[a]->getName() << " over " << children[b]->getName());
                CHECK_FALSE (first.intersects (second));
            }
    }
}

TEST_CASE ("A strip keeps its cabinet's colour through a theme change", "[ui]")
{
    // A strip wears its slot's colour -- the bar at the head of its row and the cut band -- and
    // anything handed that colour once keeps a snapshot. The window applies its colours
    // and *then* tells every child, so a strip that took the colour at construction and
    // did not take it again would stay on the old one while the graph above it moved.
    using namespace Celine;

    const struct Restore { ~Restore() { Theme::palette().reset(); } } restore;

    juce::ScopedJuceInitialiser_GUI gui;

    PluginProcessor plugin;
    IrStripControl strip { plugin, 1 };
    strip.setSize (1000, IrStripControl::preferredHeight());

    const auto count = [&strip] (juce::Colour wanted)
    {
        const auto image = strip.createComponentSnapshot (strip.getLocalBounds(), true, 1.0f);
        int n = 0;

        for (int y = 0; y < image.getHeight(); ++y)
            for (int x = 0; x < image.getWidth(); ++x)
                if (image.getPixelAt (x, y).getARGB() == wanted.getARGB())
                    ++n;

        return n;
    };

    REQUIRE (count (Theme::irRed()) > 150);

    // Somewhere else in the window moves a colour, and every child is told.
    const juce::Colour moved (0xff123456);
    Theme::palette().set (Theme::Role::irRed, moved);
    strip.sendLookAndFeelChange();

    CHECK (count (moved) > 150);
}

TEST_CASE ("The bypass button follows a bypass pressed in the host", "[ui]")
{
    // The host's bypass is the plugin's own parameter now, so pressing it there has to
    // light the button here -- otherwise the toolbar says the plugin is on while the
    // host has switched it out.
    PluginProcessor plugin;
    REQUIRE (plugin.getBypassParameter() != nullptr);

    std::unique_ptr<juce::AudioProcessorEditor> editor (plugin.createEditorAndMakeActive());
    REQUIRE (editor != nullptr);

    juce::Button* bypass = nullptr;

    for (auto* child : contentOf (*editor).getChildren())
        if (auto* button = dynamic_cast<juce::Button*> (child); button != nullptr && button->getName() == "Bypass")
            bypass = button;

    REQUIRE (bypass != nullptr);
    REQUIRE_FALSE (bypass->getToggleState());

    plugin.getBypassParameter()->setValueNotifyingHost (1.0f);
    CHECK (bypass->getToggleState());

    plugin.getBypassParameter()->setValueNotifyingHost (0.0f);
    CHECK_FALSE (bypass->getToggleState());

    plugin.editorBeingDeleted (editor.get());
}

TEST_CASE ("The routing hangs from the top of the pad, across its width", "[ui][layout][routing]")
{
    // One panel: how the cabinets are wired, then how much of each wiring is heard.
    // A header a few pixels off the pad's edges reads as a separate control that
    // happens to be nearby.
    LoadedEditor loaded;

    juce::Rectangle<int> header, pad;

    for (auto* child : contentOf (*loaded.editor).getChildren())
    {
        if (auto* found = dynamic_cast<Celine::RoutingSelector*> (child))
            header = found->getBounds();

        if (auto* found = dynamic_cast<Celine::BlendPad*> (child))
            pad = found->getBounds();
    }

    REQUIRE_FALSE (header.isEmpty());
    REQUIRE_FALSE (pad.isEmpty());

    CHECK (header.getX() == pad.getX());
    CHECK (header.getRight() == pad.getRight());
    CHECK (header.getBottom() == pad.getY());
}

TEST_CASE ("The routing buttons set the routing, and follow the host", "[ui][routing]")
{
    LoadedEditor loaded;

    Celine::RoutingSelector* selector = nullptr;

    for (auto* child : contentOf (*loaded.editor).getChildren())
        if (auto* found = dynamic_cast<Celine::RoutingSelector*> (child))
            selector = found;

    REQUIRE (selector != nullptr);

    std::vector<juce::Button*> buttons;

    for (auto* child : selector->getChildren())
        if (auto* button = dynamic_cast<juce::Button*> (child))
            buttons.push_back (button);

    REQUIRE (buttons.size() == Parameters::routingNames.size());

    auto* parameter = loaded.plugin.getAPVTS().getRawParameterValue (ParamID::routing);

    // In the order the parameter offers them, left to right.
    buttons[(size_t) Parameters::Routing::series]->triggerClick();
    loaded.pump();

    CHECK (juce::roundToInt (parameter->load()) == (int) Parameters::Routing::series);
    CHECK (buttons[(size_t) Parameters::Routing::series]->getToggleState());
    CHECK_FALSE (buttons[(size_t) Parameters::Routing::parallel]->getToggleState());

    // And a host moving it moves the buttons.
    auto* routing = loaded.plugin.getAPVTS().getParameter (ParamID::routing);
    routing->setValueNotifyingHost (routing->convertTo0to1 ((float) Parameters::Routing::twoChains));
    loaded.pump();

    CHECK (selector->getRouting() == Parameters::Routing::twoChains);
    CHECK (buttons[(size_t) Parameters::Routing::twoChains]->getToggleState());
}

TEST_CASE ("Empty slots are one outline under the loaded rows", "[ui][layout]")
{
    // With nothing loaded the table is a single outline saying so; with every slot
    // loaded there is no outline at all and a row per cabinet.
    const auto find = [] (juce::Component& editor)
    {
        std::pair<Celine::CabinetDropZone*, int> found { nullptr, 0 };

        for (auto* child : contentOf (editor).getChildren())
        {
            if (auto* zone = dynamic_cast<Celine::CabinetDropZone*> (child))
                found.first = zone;

            if (auto* strip = dynamic_cast<Celine::IrStripControl*> (child); strip != nullptr && strip->isVisible())
                ++found.second;
        }

        return found;
    };

    {
        PluginProcessor plugin;
        std::unique_ptr<juce::AudioProcessorEditor> editor (plugin.createEditorAndMakeActive());
        juce::MessageManager::getInstance()->runDispatchLoopUntil (100);

        const auto [zone, rows] = find (*editor);

        REQUIRE (zone != nullptr);
        CHECK (zone->isVisible());
        CHECK (zone->isNothingLoaded());
        CHECK (rows == 0);

        plugin.editorBeingDeleted (editor.get());
    }

    LoadedEditor loaded;
    const auto [zone, rows] = find (*loaded.editor);

    REQUIRE (zone != nullptr);
    CHECK_FALSE (zone->isVisible());
    CHECK (rows == ParamID::numSlots);
}
