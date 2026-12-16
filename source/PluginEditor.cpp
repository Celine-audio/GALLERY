#include "PluginEditor.h"

#include "ProductInfo.h"
#include "Settings.h"
#include <CelineUI/EmbeddedAssets.h>

using namespace Celine;

namespace
{
    // Laid out once at 1400 x 667 and scaled as a whole, matching PHONICS.
    constexpr float aspectRatio = (float) PluginEditor::designWidth / (float) PluginEditor::designHeight;

    constexpr int defaultWidth = PluginEditor::designWidth;
    constexpr int defaultHeight = PluginEditor::designHeight;

    /** Below this the mono readouts stop being legible. */
    constexpr int minimumWidth = 900;

    /** The left column, the library over the blend: a fixed width, as PHONICS's inspector
        is, so the pad stays the size it was designed at and the graph takes the rest. */
    constexpr int leftWidth = 260;

    /** The cabinet table's two heading rows: the groups over a rule, then the columns. */
    constexpr int groupHeight = 20;
    constexpr int hintHeight = 20;

    // The kit's toolbar band, the same one AURA and PHONICS wear.
    constexpr int toolbarHeight = Theme::toolbarHeight;

    /** PHONICS's page: 10 px in from the window's edges under the toolbar, its contents
        Ui::Space::outer in from its own. */
    constexpr int pageInset = 10;

    /** Between the page's two halves: a rule, with the page's outer margin either side of
        it, as PHONICS divides its own. */
    constexpr int halfGap = Ui::Space::outer;

    /** Between the four strips, and between the left column's two sections. */
    constexpr int gap = Ui::Space::gutter;

    /** The routing's heading band: a row of fields and a cell above its rule. */
    constexpr int routingHeight = Ui::Space::row + Ui::Space::cell * 2;

    /** How often the window redraws. Sixty so that the strips and the blend pad follow
        the pointer rather than stepping after it. */
    constexpr int refreshHz = 60;

    /** ...but the analyser is rebuilt every other tick, not every one.

        Under the spectrum view refreshing it sums four responses and transforms the
        result, which is far more than one frame's worth of work -- doing it sixty times
        a second while somebody drags the blend pad is how the pad came to stall on
        Windows in the first place. Thirty was enough for the picture then and is enough
        now; what wanted the extra frames is everything else in here. */
    constexpr int analyserEveryNthTick = 2;

    const juce::String ellipsis = juce::String::fromUTF8 ("\xe2\x80\xa6");
}

//==============================================================================
PluginEditor::PluginEditor (PluginProcessor& p)
    : AudioProcessorEditor (&p),
      processorRef (p)
{
    setLookAndFeel (&lookAndFeel);

    // A tooltip is drawn by the look and feel into a window parented to the editor; left
    // opaque, anything it does not paint comes out as whatever was in the buffer.
    tooltips.setOpaque (false);

    // Read before anything below can lay the window out. Everything that does writes
    // the size back into the state, so reading afterwards returns whatever the last of
    // those wrote -- which, before setSize, is zero.
    const auto& state = processorRef.getAPVTS().state;
    const auto storedWidth = (int) state.getProperty ("uiWidth", defaultWidth);
    const auto storedHeight = (int) state.getProperty ("uiHeight", defaultHeight);

    canvas.painter = [this] (juce::Graphics& g) { paintCanvas (g); };
    canvas.overChildrenPainter = [this] (juce::Graphics& g) { paintCanvasOverChildren (g); };
    canvas.setSize (designWidth, designHeight);
    addAndMakeVisible (canvas);

    buildToolbar();
    buildContent();
    layOutDesign();

    setResizable (true, true);
    setResizeLimits (minimumWidth, juce::roundToInt ((float) minimumWidth / aspectRatio),
                     designWidth * 3, designHeight * 3);

    if (auto* limits = getConstrainer())
        limits->setFixedAspectRatio ((double) aspectRatio);

    processorRef.setUiActive (true);

    // The theme is process-wide, so a colour changed in one window has to reach every
    // other -- including this one, when the change was made somewhere else.
    Theme::palette().addChangeListener (this);

    // Once, here, rather than on a timer: another instance may have saved a theme since
    // this module last looked, and a window opening is the moment that can matter. The
    // disk is not touched again unless somebody asks it to be.
    Theme::palette().refreshFromDisk();

    // Fast enough that dragging a control moves the curve with the pointer, slow enough to
    // cost nothing when nothing is moving -- see signature(), which is what most of
    // these ticks do and then stop.
    startTimerHz (refreshHz);

    // Last: setSize fires resized(), which lays out children that must exist by then.
    setSize (storedWidth, storedHeight);
}

void PluginEditor::buildToolbar()
{
    // Settings and bypass as two square icon buttons, PHONICS's and AURA's.
    const auto iconButton = [this] (Ui::PaintedButton& button, std::unique_ptr<juce::Drawable>& icon, bool isBypass)
    {
        button.painter = [&icon, isBypass, &button] (juce::Graphics& g, juce::Rectangle<float> area, bool hovered, bool down)
        {
            // Running is the ordinary state, so the button looks like its neighbours;
            // bypassed is the state worth noticing, so that is the one that goes red.
            const auto on = isBypass && button.getToggleState();
            g.setColour (Theme::underPointer (on ? Theme::danger() : Theme::phTile(), hovered, down));
            g.fillRect (area);

            if (icon != nullptr)
                icon->drawWithin (g, area.withSizeKeepingCentre (17.0f, 17.0f), juce::RectanglePlacement::centred, 1.0f);
        };

        button.setTooltip (button.getName());
        canvas.addAndMakeVisible (button);
    };

    bypassButton.setClickingTogglesState (true);
    iconButton (bypassButton, powerIcon, true);
    iconButton (settingsButton, gearIcon, false);
    settingsButton.onClick = [this] { showSettingsMenu(); };

    // Read back out of the parameter rather than out of the button, so the red fill follows
    // automation and the host's own bypass as well as clicks.
    bypassAttachment = std::make_unique<juce::ButtonParameterAttachment> (
        *processorRef.getAPVTS().getParameter (ParamID::bypass), bypassButton);

    // Exporting the blend: the toolbar's, as AURA's and PHONICS's EXPORT IR are.
    exportButton.setWantsKeyboardFocus (false);
    exportButton.setMouseClickGrabsKeyboardFocus (false);
    exportButton.onClick = [this] { exportBlend(); };
    canvas.addAndMakeVisible (exportButton);

    canvas.addAndMakeVisible (outputFader);

    applyColours();
}

PluginEditor::~PluginEditor()
{
    Theme::palette().removeChangeListener (this);

    stopTimer();

    processorRef.setUiActive (false);
    setLookAndFeel (nullptr);
}

//==============================================================================
void PluginEditor::buildContent()
{
    {
        // The folder belongs to the person rather than to the project -- see Settings.
        // The session's own copy is the fallback, so a project saved before there was a
        // machine-wide answer still opens on the folder it was saved with.
        auto folder = Settings::libraryFolder();

        if (! folder.isDirectory())
        {
            const juce::String remembered = processorRef.getAPVTS().state
                                                .getProperty (ParamID::libraryFolderProperty,
                                                              juce::String());

            folder = juce::File (remembered);
        }

        library.setFolder (folder);
    }

    library.onFolderChosen = [this] (const juce::File& chosen)
    {
        Settings::setLibraryFolder (chosen);

        // Kept in the session as well, so a project carried to a machine that has never
        // run this plugin opens where it was left rather than on nothing.
        processorRef.getAPVTS().state.setProperty (ParamID::libraryFolderProperty,
                                                   chosen.getFullPathName(), nullptr);
    };

    canvas.addAndMakeVisible (library);

    blendPad.onDragged = [this] (float x, float y) { setBlend (x, y); };
    blendPad.onGesture = [this] (bool starting) { beginBlendGesture (starting); };
    canvas.addAndMakeVisible (blendPad);

    routingSelector.onChanged = [this] (Parameters::Routing routing)
    {
        blendPad.setRouting (routing);

        // The connectors between the strips are drawn by this window.
        canvas.repaint();
    };

    blendPad.setRouting (routingSelector.getRouting());
    canvas.addAndMakeVisible (routingSelector);

    // A file dropped on the outline, or a click on it, goes to the first empty slot.
    dropZone.onFileDropped = [this] (const juce::File& file)
    {
        if (auto* strip = firstEmptyStrip())
            strip->load (file);
    };

    dropZone.onClicked = [this]
    {
        if (auto* strip = firstEmptyStrip())
            strip->chooseFile();
    };

    canvas.addChildComponent (dropZone);

    analyser.onViewChanged = [this] { feed.refresh(); };
    analyser.onZoomChanged = [this] { feed.refresh(); };
    analyser.onSplitChanged = [this] { feed.refresh(); };

    analyser.onShowOutputChanged = [this] (bool shouldShow)
    {
        processorRef.setOutputAnalysisEnabled (shouldShow);

        if (! shouldShow)
            analyser.getSpectrum().setOutputSpectrum ({});
    };

    canvas.addAndMakeVisible (analyser);

    for (int slot = 0; slot < ParamID::numSlots; ++slot)
    {
        auto strip = std::make_unique<IrStripControl> (processorRef, slot);
        canvas.addAndMakeVisible (*strip);
        strips[(size_t) slot] = std::move (strip);
    }

    refreshBlendPad();

    feed.prepare (processorRef.getSampleRate());

    // The processor follows the switch rather than the other way round: a previous
    // editor may have left the measurement running or switched off, and either way what
    // the audio thread is measuring has to be what this window is about to draw.
    processorRef.setOutputAnalysisEnabled (analyser.isShowingOutput());

    feed.refresh();
}

void PluginEditor::layOutContent (juce::Rectangle<int> area)
{
    const auto column = leftWidth;

    auto left = area.removeFromLeft (column);
    area.removeFromLeft (halfGap);
    divider = area.removeFromLeft (1);
    area.removeFromLeft (halfGap);

    // The pad is square, and that is not decoration: the two axes are the same kind of
    // quantity, so a dot two thirds of the way across has to mean what a dot two thirds
    // of the way up does.
    //
    // Taken from the bottom, so the pad's own size decides the split and the library
    // gets what is left. The routing hangs above it as its heading, the two one section:
    // how the cabinets are wired, then how much of each wiring is heard.
    blendPad.setBounds (left.removeFromBottom (juce::jmin (column, left.getHeight())));
    routingSelector.setBounds (left.removeFromBottom (routingHeight));
    left.removeFromBottom (gap * 2);
    library.setBounds (left);

    // What is left is the graph with the cabinet table beneath it: a row per cabinet, the
    // way PHONICS lists its microphones, so a setting is read down its column across all
    // four and the window needs no more than one row's width.
    auto table = area.removeFromBottom (groupHeight + Ui::Space::cell + hintHeight
                                        + ParamID::numSlots * (IrStripControl::preferredHeight() + Ui::Space::cell));
    // One gutter, not two: the graph already ends in its own band of frequency labels,
    // and a second gutter under that left a gap the rows use better.
    area.removeFromBottom (gap);

    analyser.setBounds (area);

    tableGroups = table.removeFromTop (groupHeight);
    table.removeFromTop (Ui::Space::cell);
    tableHints = table.removeFromTop (hintHeight);

    table.removeFromTop (Ui::Space::cell);
    tableRows = table;
    layOutRows();
}

void PluginEditor::layOutRows()
{
    // The occupied slots a row each, at the top and in slot order; every empty slot one
    // outline under them, filling what is left. Four rows of controls for cabinets that do
    // not exist read as settings to make; one outline reads as a place to put a cabinet.
    auto area = tableRows;
    shownOccupancy = occupancy();

    for (int slot = 0; slot < ParamID::numSlots; ++slot)
    {
        auto& strip = *strips[(size_t) slot];
        const auto occupied = (shownOccupancy & (1 << slot)) != 0;

        strip.setVisible (occupied);

        if (! occupied)
            continue;

        strip.setBounds (area.removeFromTop (IrStripControl::preferredHeight()));
        area.removeFromTop (Ui::Space::cell);
    }

    dropZone.setNothingLoaded (shownOccupancy == 0);
    dropZone.setVisible (shownOccupancy != (1 << ParamID::numSlots) - 1);
    dropZone.setBounds (area);

    canvas.repaint();
}

int PluginEditor::occupancy() const
{
    auto bits = 0;

    for (int slot = 0; slot < ParamID::numSlots; ++slot)
        if (strips[(size_t) slot]->isOccupied())
            bits |= 1 << slot;

    return bits;
}

IrStripControl* PluginEditor::firstEmptyStrip() const
{
    for (const auto& strip : strips)
        if (! strip->isOccupied())
            return strip.get();

    return nullptr;
}

//==============================================================================
void PluginEditor::timerCallback()
{
    // The update question and notice, only with the window on screen, one at a time.
    updates.poll();

    for (auto& strip : strips)
        strip->refresh();

    // A slot filled or emptied -- by a load, a drop, the cross, or a session restored --
    // and the rows move to make room or close up.
    if (occupancy() != shownOccupancy)
        layOutRows();

    refreshBlendPad();

    // The expensive half, at half the rate. See analyserEveryNthTick.
    if (++analyserTick < analyserEveryNthTick)
        return;

    analyserTick = 0;

    feed.refreshOutput();

    if (feed.hasChanged())
        feed.refresh();
}

//==============================================================================
void PluginEditor::refreshBlendPad()
{
    // Polled like everything else: a host can move the blend, and a file can arrive in
    // a slot, without this window being touched -- so a pad wired only to its own mouse
    // would be a pad that is right except when something else is driving.
    auto& state = processorRef.getAPVTS();

    blendPad.setPosition (state.getRawParameterValue (ParamID::blendX)->load(),
                          state.getRawParameterValue (ParamID::blendY)->load());

    auto anythingLoaded = false;

    for (int slot = 0; slot < ParamID::numSlots; ++slot)
    {
        const auto loaded = processorRef.isSlotLoaded (slot);

        blendPad.setLoaded (slot, loaded);
        anythingLoaded |= loaded;
    }

    if (exportButton.isEnabled() != anythingLoaded)
    {
        exportButton.setEnabled (anythingLoaded);
        exportButton.setTooltip (anythingLoaded ? "Export the blend as a stereo response."
                                                : "Load a cabinet before exporting the blend.");
    }
}

void PluginEditor::exportBlend()
{
    juce::AudioBuffer<float> rendered;

    if (! processorRef.renderBlend (rendered))
        return;

    const auto folder = library.getFolder();

    exportChooser = std::make_unique<juce::FileChooser> (
        "Export the blend as a stereo response",
        (folder.isDirectory() ? folder : juce::File::getSpecialLocation (juce::File::userMusicDirectory))
            .getChildFile (juce::String (JucePlugin_Name).toLowerCase() + "-blend.wav"),
        "*.wav");

    const auto rate = processorRef.getSampleRate();

    exportChooser->launchAsync (juce::FileBrowserComponent::saveMode
                                    | juce::FileBrowserComponent::canSelectFiles
                                    | juce::FileBrowserComponent::warnAboutOverwriting,
                                [this, rendered, rate] (const juce::FileChooser& browser)
    {
        const auto file = browser.getResult();

        if (file.getFullPathName().isEmpty())
            return;

        file.deleteFile();

        juce::WavAudioFormat format;
        std::unique_ptr<juce::OutputStream> stream (file.createOutputStream());

        if (stream == nullptr)
        {
            Ui::showPrompt (this, juce::String (JucePlugin_Name) + " export", "Could not export the blend",
                                "That file could not be written to.", { "OK" });
            return;
        }

        // Twenty-four bit, which is what cabinet responses are distributed as and what
        // every loader reads. Float would keep the last few bits of a signal whose
        // loudest point is already at unity, which is nothing anybody can hear.
        const auto writer = format.createWriterFor (stream, juce::AudioFormatWriterOptions()
                                                                .withSampleRate (rate)
                                                                .withNumChannels (2)
                                                                .withBitsPerSample (24));

        if (writer == nullptr)
            return;

        writer->writeFromAudioSampleBuffer (rendered, 0, rendered.getNumSamples());

        // Listed straight away if it landed in the folder being shown, so exporting
        // into your own library does not need the folder choosing again.
        if (file.getParentDirectory() == library.getFolder())
            library.setFolder (library.getFolder());
    });
}

juce::RangedAudioParameter* PluginEditor::blendParameter (const char* id) const
{
    return processorRef.getAPVTS().getParameter (id);
}

void PluginEditor::setBlend (float x, float y)
{
    for (const auto& axis : { std::pair { ParamID::blendX, x },
                              std::pair { ParamID::blendY, y } })
        if (auto* parameter = blendParameter (axis.first))
            parameter->setValueNotifyingHost (parameter->convertTo0to1 (axis.second));

    // Deliberately *not* refreshed here.
    //
    // This used to lead the poll rather than wait for it, to spare the mix curve a
    // frame of lag. The cost of that is a full recompute per mouse-move: under the
    // spectrum view refresh() sums four responses and takes an FFT of the result, which
    // is far more than one mouse event's worth of work. macOS hides it by coalescing
    // moves; Windows delivers every one, so the message queue backed up and the pad
    // only caught up when the pointer stopped -- and only under the spectrum, because
    // the waveform view merely re-summarises what is already computed.
    //
    // The timer picks it up within a frame anyway: the blend is in the feed's signature,
    // so hasChanged() is true on the next tick. The dot itself never waited on any of
    // this -- the pad draws it as the pointer moves.
}

void PluginEditor::beginBlendGesture (bool starting)
{
    for (const auto* id : { ParamID::blendX, ParamID::blendY })
        if (auto* parameter = blendParameter (id))
        {
            if (starting)
                parameter->beginChangeGesture();
            else
                parameter->endChangeGesture();
        }
}

//==============================================================================
void PluginEditor::paint (juce::Graphics& g)
{
    g.fillAll (Theme::phWindow());
}

void PluginEditor::paintCanvas (juce::Graphics& g)
{
    g.fillAll (Theme::phWindow());

    // LEAN's masthead: a rule under the band, whose it is, a hairline, what it is.
    Ui::drawMasthead (g, (float) designWidth, (float) toolbarHeight, logo.get(), "GALLERY 2");

    // The page, a step lighter than the window round it, and the rule between its halves.
    g.setColour (Theme::phPage());
    g.fillRect (page);

    g.setColour (Theme::phRule());
    g.fillRect (divider);

    paintTableHeadings (g);
}

void PluginEditor::paintTableHeadings (juce::Graphics& g)
{
    using Column = IrStripControl::Column;

    // Measured from the same rectangles the rows lay their controls out in, so a name
    // cannot drift off the column it names.
    const auto groups = IrStripControl::columnsWithin (tableGroups);
    const auto hints = IrStripControl::columnsWithin (tableHints);

    // The groups, each over a rule that spans its columns, as PHONICS heads SIGNAL and
    // POSITION.
    const struct { const char* name; Column first, last; } spans[] = {
        { "SIGNAL",    IrStripControl::statesColumn, IrStripControl::resColumn },
        { "PLACEMENT", IrStripControl::alignColumn,  IrStripControl::panColumn },
        { "EQ",        IrStripControl::lowColumn,    IrStripControl::highColumn },
    };

    for (const auto& span : spans)
    {
        const auto area = groups[(size_t) span.first].getUnion (groups[(size_t) span.last]).toFloat();

        Ui::textOnCaps (g, span.name, area.withTrimmedBottom (5.0f).withTop (area.getY() + 2.0f),
                        Ui::spaced (Ui::medium (7.0f), 1.4f), Theme::phLabel());

        g.setColour (Theme::phRule());
        g.fillRect (area.withTop (area.getBottom() - 1.0f));
    }

    // Each column's name, faint, centred over it -- the row's own name and the file's
    // flush left, where what is under them starts.
    const char* const names[] = { "CAB", "S \xc2\xb7 M \xc2\xb7 \xc3\x98", "IMPULSE RESPONSE", "RES",
                                  "ALIGN MS", "PAN", "LOW DB", "CUT", "HIGH DB", "CH" };

    for (size_t i = 0; i < hints.size(); ++i)
    {
        const auto left = i == (size_t) IrStripControl::cabColumn || i == (size_t) IrStripControl::fileColumn;
        auto area = hints[i].toFloat();

        if (i == (size_t) IrStripControl::fileColumn)
            area.removeFromLeft (8.0f);

        Ui::textOnCaps (g, juce::String::fromUTF8 (names[i]), area, Ui::spaced (Ui::medium (7.0f), 1.0f),
                        i == (size_t) IrStripControl::cabColumn ? Theme::phLabel() : Theme::phFaint(),
                        left ? juce::Justification::centredLeft : juce::Justification::centred);
    }
}

void PluginEditor::paintCanvasOverChildren (juce::Graphics& g)
{
    // Where one cabinet feeds the next, its row's colour bar runs on into the next row's
    // across the gap between them, blending from one colour to the other: the rows joined
    // the way the cabinets are. Without it the rows look exactly as they do in parallel, and a
    // muted cabinet that lets the signal through instead of silencing it looks like a
    // fault rather than like a chain.
    const auto routing = routingSelector.getRouting();

    for (int slot = 0; slot < ParamID::numSlots - 1; ++slot)
    {
        if (! strips[(size_t) slot]->isVisible() || ! strips[(size_t) slot + 1]->isVisible())
            continue;

        if (! Parameters::feedsNext (routing, slot))
            continue;

        const auto from = strips[(size_t) slot]->getBounds().toFloat();
        const auto to = strips[(size_t) slot + 1]->getBounds().toFloat();

        // The bar is the first three pixels of the row (IrStripControl::paint).
        const juce::Rectangle<float> gapBar (from.getX(), from.getCentreY(), 3.0f, to.getCentreY() - from.getCentreY());

        g.setGradientFill (juce::ColourGradient (Theme::irSlot (slot), { gapBar.getX(), from.getBottom() },
                                                 Theme::irSlot (slot + 1), { gapBar.getX(), to.getY() }, false));
        g.fillRect (gapBar.withTop (from.getBottom() - 1.0f).withBottom (to.getY() + 1.0f));
    }
}

void PluginEditor::layOutDesign()
{
    // The toolbar, right to left from the edge: settings, bypass, the trim, and EXPORT IR --
    // AURA's and PHONICS's places and sizes.
    settingsButton.setBounds (designWidth - 12 - 33, 6, 33, 33);
    bypassButton.setBounds (settingsButton.getX() - 4 - 33, 6, 33, 33);
    outputFader.setBounds (bypassButton.getX() - 16 - Ui::OutputFader::preferredWidth, 10,
                           Ui::OutputFader::preferredWidth, 24);
    exportButton.setBounds (outputFader.getX() - 24 - 104, 9, 104, 27);

    page = juce::Rectangle<int> (0, 0, designWidth, designHeight).withTrimmedTop (toolbarHeight).reduced (pageInset);

    layOutContent (page.reduced (Ui::Space::outer));
}

void PluginEditor::resized()
{
    // Remembered so reopening the editor lands where you left it.
    auto& state = processorRef.getAPVTS().state;

    // Zero is not a size worth remembering. resized() runs during construction, before
    // setSize, and storing what it sees then is how the stored size becomes the reason
    // the window will not open.
    if (state.isValid() && getWidth() > 0 && getHeight() > 0)
    {
        state.setProperty ("uiWidth", getWidth(), nullptr);
        state.setProperty ("uiHeight", getHeight(), nullptr);
    }

    const auto scale = juce::jmin ((float) getWidth() / (float) designWidth, (float) getHeight() / (float) designHeight);
    const auto offsetX = ((float) getWidth() - (float) designWidth * scale) * 0.5f;
    const auto offsetY = ((float) getHeight() - (float) designHeight * scale) * 0.5f;

    canvas.setTransform (juce::AffineTransform::scale (scale).translated (offsetX, offsetY));
}

//==============================================================================
void PluginEditor::showSettingsMenu()
{
    juce::PopupMenu menu;

    // Whether to look for a newer version once each time the plugin starts.
    menu.addItem (updates.menuItem());

    juce::PopupMenu::Item theme ("Theme" + ellipsis);
    theme.setAction ([this] { Ui::showThemeWindow (this); });
    menu.addItem (theme);

    juce::PopupMenu::Item about ("About " + juce::String (JucePlugin_Name) + ellipsis);
    about.setAction ([this] { Ui::showAboutWindow (this); });
    menu.addItem (about);

    // A menu has no parent to inherit a look and feel from.
    menu.setLookAndFeel (&lookAndFeel);
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&settingsButton));
}

void PluginEditor::applyColours()
{
    // The graph is drawn from colours the feed hands it, and the feed only rebuilds
    // when the audio or the layout moves -- neither of which a theme change does.
    feed.invalidate();

    // Re-read from the binary and tinted here rather than in the constructor. Tinting
    // writes the colour into the drawable, so a second pass would be colouring the
    // result of the first rather than the artwork -- which is how a mark ends up stuck
    // on whatever colour the theme happened to be when the window opened.
    logo = Assets::drawable ("logo.svg");
    powerIcon = Assets::drawable ("power-off-solid-full.svg");
    gearIcon = Assets::drawable ("gear-solid-full.svg");

    for (auto* art : { logo.get(), powerIcon.get(), gearIcon.get() })
        if (art != nullptr)
            Assets::tint (*art, Theme::phInk());

    canvas.repaint();
    repaint();
}

void PluginEditor::changeListenerCallback (juce::ChangeBroadcaster*)
{
    // First, because applyColours may read colours back out of it.
    //
    // Everything JUCE draws for us is *told* its colours, so the look and feel has to
    // re-read them before anything repaints -- see PluginLookAndFeel::applyPalette.
    lookAndFeel.applyPalette();

    applyColours();

    // And every child that took a colour once and kept it gets a chance to take it
    // again. JUCE walks the tree for us; a control that snapshots colours says so by
    // overriding lookAndFeelChanged().
    sendLookAndFeelChange();

    canvas.repaint();
    repaint();
}
