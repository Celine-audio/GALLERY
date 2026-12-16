#include "AnalyserGraph.h"

#include "PlotGeometry.h"

using namespace Celine;

namespace
{
    /** The switches in the plot's corner: a row tall, wide enough for OUTPUT. */
    constexpr int buttonWidth = 64;
    constexpr int buttonHeight = Ui::Space::row;
}

//==============================================================================
AnalyserGraph::AnalyserGraph()
{
    views.setItems ({ "SPECTRUM", "WAVEFORM" });
    views.onSelect = [this] (int index) { setView (index == 0 ? View::spectrum : View::waveform); };
    addAndMakeVisible (views);

    addAndMakeVisible (spectrum);
    addChildComponent (waveform);

    for (auto* button : { &zoomButton, &outputButton, &splitButton })
    {
        button->setGlyph (button->getName());
        button->setClickingTogglesState (true);
    }

    zoomButton.setTooltip ("Zoom to the first few milliseconds for precise alignment.");

    zoomButton.onClick = [this]
    {
        waveform.setZoomed (zoomButton.getToggleState());

        if (onZoomChanged != nullptr)
            onZoomChanged();
    };

    addChildComponent (zoomButton);

    // On to begin with. It is the only trace that moves on its own, and a graph that
    // sits perfectly still until you find the switch reads as a picture rather than as
    // a meter.
    outputButton.setToggleState (true, juce::dontSendNotification);
    outputButton.setTooltip ("Show the frequency analyser (post).");

    outputButton.onClick = [this]
    {
        if (onShowOutputChanged != nullptr)
            onShowOutputChanged (outputButton.getToggleState());
    };

    addAndMakeVisible (outputButton);

    splitButton.setTooltip ("Show the distinct IR spectra.");

    splitButton.onClick = [this]
    {
        if (onSplitChanged != nullptr)
            onSplitChanged();
    };

    addAndMakeVisible (splitButton);
}

void AnalyserGraph::setView (View newView)
{
    if (newView == view)
        return;

    view = newView;

    const auto showingSpectrum = view == View::spectrum;

    views.setCurrent (showingSpectrum ? 0 : 1);

    spectrum.setVisible (showingSpectrum);
    waveform.setVisible (! showingSpectrum);
    zoomButton.setVisible (! showingSpectrum);
    outputButton.setVisible (showingSpectrum);
    splitButton.setVisible (showingSpectrum);

    if (onViewChanged != nullptr)
        onViewChanged();
}

//==============================================================================
void AnalyserGraph::paint (juce::Graphics& g)
{
    // The section's title, in the face every section title on the page is set in.
    Ui::textOnCaps (g, "RESPONSE",
                    getLocalBounds().removeFromTop (Ui::Space::sectionHeader).toFloat(),
                    Ui::spaced (Ui::heavy (11.0f), 2.0f), Theme::phInk());
}

void AnalyserGraph::resized()
{
    auto area = getLocalBounds();

    auto heading = area.removeFromTop (headingHeight).removeFromTop (Ui::Space::sectionHeader);
    views.setBounds (heading.removeFromRight (juce::jmin (220, heading.getWidth())));

    spectrum.setBounds (area);
    waveform.setBounds (area);

    // The two share a corner, and only one of them is ever on show: zoom belongs to
    // the waveform, the output backdrop to the spectrum.
    //
    // Placed against the *plot* rather than against this component, and inset equally
    // from its top and right edges -- the 0 dB line and the 20 kHz one, which are the
    // two rules the eye reads the corner against.
    const auto plot = PlotGeometry::plotAreaWithin (area.toFloat()).toNearestInt();

    constexpr int inset = 10;

    const auto corner = juce::Rectangle<int> (plot.getRight() - inset - buttonWidth,
                                              plot.getY() + inset,
                                              buttonWidth, buttonHeight);

    zoomButton.setBounds (corner);
    outputButton.setBounds (corner);

    // Beside the output switch, which is the other thing that decides what the spectrum
    // is showing rather than how it is drawn.
    splitButton.setBounds (corner.translated (-(buttonWidth + Ui::Space::cell), 0));
}
