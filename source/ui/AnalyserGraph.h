#pragma once

#include "Lean.h"
#include "MultiSpectrumDisplay.h"
#include "MultiWaveformDisplay.h"

#include <CelineUI/Theme.h>

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>

namespace Celine
{
    /**
        The graph, and the switch that decides which of the two it is showing.

        One at a time rather than both, which is what the sibling plugin this kit came
        from does: there the two views are two ends of one signal path and you want to
        watch both. Here they are two questions about the same four responses -- how do
        they sit against each other in frequency, and how do they sit against each
        other in time -- and each wants the whole width of the window to answer it.

        Drawn as a LEAN section: its title on the left of the heading row and the two views
        as a breadcrumb on the right of it, as PHONICS switches between ROOM and CABINET;
        the plot under it, with the switches that change what it draws standing in its
        top corner, as AURA's PREVIEW does.
    */
    class AnalyserGraph : public juce::Component
    {
    public:
        AnalyserGraph();

        enum class View { spectrum, waveform };

        View getView() const noexcept { return view; }

        /** Brings a view to the front, as clicking its name does. */
        void setView (View);

        /** Told when the view moves, so the editor can refresh whichever has just come
            to the front rather than keeping both fed. */
        std::function<void()> onViewChanged;

        MultiSpectrumDisplay& getSpectrum() noexcept { return spectrum; }
        MultiWaveformDisplay& getWaveform() noexcept { return waveform; }

        bool isZoomed() const noexcept { return waveform.isZoomed(); }

        /** Told when the zoom switch moves, for the same reason: the summaries have to
            be made again over the new window. */
        std::function<void()> onZoomChanged;

        /** Whether the output backdrop is switched on, and a way to be told when that
            changes -- the measurement costs the audio thread something, so it is
            started and stopped rather than merely drawn or not. */
        bool isShowingOutput() const noexcept { return outputButton.getToggleState(); }
        std::function<void (bool)> onShowOutputChanged;

        /** Whether the four cabinets are drawn separately rather than as the one curve
            they add up to. Off by default: what somebody blending is listening to is
            the sum, and four curves are the answer to a different question -- which is
            why this is a switch rather than the only view. */
        bool isSplit() const noexcept { return splitButton.getToggleState(); }
        std::function<void()> onSplitChanged;

        void paint (juce::Graphics&) override;
        void resized() override;

        /** The heading row: the title and the views' names, over a gutter. */
        static constexpr int headingHeight = Ui::Space::sectionHeader + Ui::Space::gutter;

    private:
        View view = View::spectrum;

        Ui::Crumbs views;

        MultiSpectrumDisplay spectrum;
        MultiWaveformDisplay waveform;

        Ui::Toggle zoomButton { "ZOOM" }, outputButton { "OUTPUT" }, splitButton { "SPLIT" };

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AnalyserGraph)
    };
} // namespace Celine
