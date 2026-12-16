#pragma once

#include "PluginProcessor.h"
#include "ui/AnalyserFeed.h"
#include "ui/AnalyserGraph.h"
#include "ui/BlendPad.h"
#include "ui/CabinetDropZone.h"
#include "ui/IrStripControl.h"
#include "ui/Lean.h"
#include "ui/LibraryPanel.h"
#include "ui/PluginLookAndFeel.h"
#include "ui/RoutingSelector.h"

#include <CelineUI/Theme.h>

#include <array>
#include <memory>
#include <vector>

/**
    The window: LEAN's masthead across the top, and the page under it -- the library and the
    blend down the left, the graph on the right with the four cabinets listed under it, a
    row each.

    Layout and wiring, and little else. What the graph draws is gathered by
    `AnalyserFeed`, which is the larger half of the job and none of it this window's:
    see there for why the pictures are polled rather than driven by the controls that
    change them.
*/
class PluginEditor : public juce::AudioProcessorEditor,
                     public juce::DragAndDropContainer,
                     private juce::Timer,
                     private juce::ChangeListener
{
public:
    explicit PluginEditor (PluginProcessor&);
    ~PluginEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    static constexpr int designWidth = 1400, designHeight = 667;

private:
    struct Canvas : juce::Component
    {
        std::function<void (juce::Graphics&)> painter;
        std::function<void (juce::Graphics&)> overChildrenPainter;

        void paint (juce::Graphics& g) override { if (painter) painter (g); }
        void paintOverChildren (juce::Graphics& g) override { if (overChildrenPainter) overChildrenPainter (g); }
    };

    //==============================================================================
    void buildToolbar();
    void buildContent();
    void layOutDesign();
    void layOutContent (juce::Rectangle<int> area);
    void paintCanvas (juce::Graphics&);
    void paintCanvasOverChildren (juce::Graphics&);

    /** The cabinet table's headings, over the rows: painted here because they belong to
        the four rows together, not to any one of them. */
    void paintTableHeadings (juce::Graphics&);

    void timerCallback() override;

    void refreshBlendPad();

    /** Counts ticks between analyser rebuilds -- see analyserEveryNthTick. */
    int analyserTick = 0;

    /** Writes the blend to a file the user picks, as a stereo response. */
    void exportBlend();

    std::unique_ptr<juce::FileChooser> exportChooser;
    juce::RangedAudioParameter* blendParameter (const char* id) const;
    void setBlend (float x, float y);
    void beginBlendGesture (bool starting);

    void showSettingsMenu();

    /** The update check's questions (CelineUI/UpdatePrompts.h), in LEAN's prompt window. */
    Celine::UpdatePrompts updates { *this, Ui::skin };

    /** The artwork this window tints once rather than at every paint. Called from the
        constructor and again on every theme change. */
    void applyColours();

    /** The theme moved. Re-reads the look and feel's colours, tells every child, and
        repaints -- which is the whole of what a theme change is from here. */
    void changeListenerCallback (juce::ChangeBroadcaster*) override;

    PluginProcessor& processorRef;
    PluginLookAndFeel lookAndFeel;

    // Every control in the window has a tooltip and none of them can show one without
    // this: JUCE needs a window to draw them in, and there is no default.
    juce::TooltipWindow tooltips { this, 600 };

    /** Laid out once at designWidth x designHeight and scaled proportionally with the window. */
    Canvas canvas;

    // The toolbar, AURA's and PHONICS's: EXPORT IR in words, the output trim, and two
    // square icon buttons -- bypass, which fills with the danger red while bypassed, and
    // settings. The same controls in the same places in all three, because they are used
    // one after the other on the same signal.
    juce::TextButton exportButton { "EXPORT IR" };
    Ui::OutputFader outputFader { processorRef.getAPVTS(), ParamID::outputGain };
    Ui::PaintedButton bypassButton { "Bypass" }, settingsButton { "Settings" };
    std::unique_ptr<juce::ButtonParameterAttachment> bypassAttachment;
    std::unique_ptr<juce::Drawable> logo, powerIcon, gearIcon;

    // Laid out in resized() and painted in paint(): the page, and the rule between its
    // two halves.
    juce::Rectangle<int> page, divider;

    // The cabinet table's two heading rows, over the four strips: the groups of columns,
    // each over a rule, then each column's name.
    juce::Rectangle<int> tableGroups, tableHints;

    // Where the rows go, under the headings. Occupied slots take a row each at the top, in
    // slot order; the empty ones are one outline under them -- see layOutRows.
    juce::Rectangle<int> tableRows;

    /** Which slots held something at the last layout, a bit each, so the rows are only laid
        out again when a slot has filled or emptied. */
    int shownOccupancy = -1;

    /** Which slots hold something now, a bit each. */
    int occupancy() const;

    void layOutRows();

    /** The first slot with nothing in it: where a file dropped on the outline goes. */
    Celine::IrStripControl* firstEmptyStrip() const;

    Celine::CabinetDropZone dropZone;

    //==============================================================================
    Celine::AnalyserGraph analyser;
    Celine::AnalyserFeed feed { processorRef, analyser };

    Celine::LibraryPanel library;

    // Bottom left, under the library and square. What used to be four gain knobs, one
    // per strip -- see BlendPad for why they were one control all along.
    Celine::BlendPad blendPad;

    // The pad's heading: how the cabinets are wired, above how much of each wiring is
    // heard. The same choice is drawn again between the strips -- see
    // paintOverChildren -- because the strips are where somebody is looking when they
    // wonder why muting one cabinet did not silence it.
    Celine::RoutingSelector routingSelector { *processorRef.getAPVTS().getParameter (ParamID::routing) };

    std::array<std::unique_ptr<Celine::IrStripControl>, (size_t) ParamID::numSlots> strips;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PluginEditor)
};
