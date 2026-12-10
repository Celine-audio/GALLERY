#pragma once

#include "PluginProcessor.h"
#include <CelineUI/Vitalo/AboutPanel.h>
#include <CelineUI/Vitalo/ThemePanel.h>
#include "ui/AnalyserFeed.h"
#include "ui/AnalyserGraph.h"
#include "ui/BlendPad.h"
#include <CelineUI/Vitalo/IconButton.h>
#include "ui/IrStripControl.h"
#include "ui/LibraryPanel.h"
#include "ui/RoutingSelector.h"
#include "ui/PluginLookAndFeel.h"
#include <CelineUI/Theme.h>

#include <array>
#include <memory>
#include <vector>

/**
    The window: the house toolbar across the top, the library panel and the graph
    below it, and the four cabinet strips across the bottom.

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
    void paintOverChildren (juce::Graphics&) override;
    void resized() override;

private:
    //==============================================================================
    void buildToolbar();
    void buildContent();
    void layOutContent (juce::Rectangle<int> area);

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

    //==============================================================================
    // Update checks (see UpdateCheck.h).

    /** Asks once per machine whether to check for updates. Closing the question means no. */
    void offerUpdateChecksOnFirstRun();

    /** Starts this launch's check if enabled. */
    void startUpdateCheckIfEnabled();

    /** "A new update is available": Download, Remind me later, or turn checks off. */
    void announceUpdate (const juce::String& version);

    /** Shows a themed question in its own window. One at a time. */
    juce::DialogWindow* launchPrompt (const juce::String& title, std::unique_ptr<juce::Component> content);

    /** Whether this window has asked the update question yet. */
    bool updateQuestionChecked = false;

    /** The prompt this window has up, if any. Null once answered. */
    juce::Component::SafePointer<juce::DialogWindow> openPrompt;

    /** The handful of colours this window takes once rather than reading as it draws. */
    void applyColours();

    /** The theme moved. Re-reads the look and feel's colours, tells every child, and
        repaints -- which is the whole of what a theme change is from here. */
    void changeListenerCallback (juce::ChangeBroadcaster*) override;
    void refreshBypassLook();

    PluginProcessor& processorRef;
    PluginLookAndFeel lookAndFeel;

    // Every control in the window has a tooltip and none of them can show one without
    // this: JUCE needs a window to draw them in, and there is no default.
    juce::TooltipWindow tooltips { this, 600 };

    Celine::Vitalo::IconButton bypassButton { "Bypass", "power-off-solid-full.svg" };
    Celine::Vitalo::IconButton settingsButton { "Settings", "gear-solid-full.svg" };

    std::unique_ptr<juce::ButtonParameterAttachment> bypassAttachment;

    std::unique_ptr<juce::Drawable> logo, wordmark;
    juce::Rectangle<int> logoBounds, wordmarkBounds, toolbarBand;
    juce::Label wordmarkText;

    //==============================================================================
    Celine::AnalyserGraph analyser;
    Celine::AnalyserFeed feed { processorRef, analyser };

    Celine::LibraryPanel library;

    // Bottom left, under the library and square. What used to be four gain knobs, one
    // per strip -- see BlendPad for why they were one control all along.
    Celine::BlendPad blendPad;

    // The pad's header: how the cabinets are wired, above how much of each wiring is
    // heard. The same choice is drawn again between the strips -- see
    // paintOverChildren -- because the strips are where somebody is looking when they
    // wonder why muting one cabinet did not silence it.
    Celine::RoutingSelector routingSelector { *processorRef.getAPVTS().getParameter (ParamID::routing) };

    // Down the right-hand edge, where AURA puts its own. The two plugins are used one
    // after the other on the same signal, and a trim that is in a different place in
    // each is a trim somebody has to go looking for.
    Celine::Vitalo::FaderControl outputFader;

    std::array<std::unique_ptr<Celine::IrStripControl>, (size_t) ParamID::numSlots> strips;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PluginEditor)
};
