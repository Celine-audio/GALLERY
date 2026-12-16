#include "IrStripControl.h"

#include "../PluginProcessor.h"
#include <CelineUI/EmbeddedAssets.h>
#include <CelineUI/Theme.h>

using namespace Celine;

namespace
{
    /** Between two cells of the row: LEAN's cell. */
    constexpr int cell = Ui::Space::cell;

    /** The columns' widths, where they are fixed -- the switches' is three squares a row tall
        and the cells between them -- and the file takes what is left, so a long name has the
        most room the window can give it. */
    constexpr int columnWidths[IrStripControl::numColumns] = {
        56,                                                          // cab
        3 * IrStripControl::preferredHeight() + 2 * Ui::Space::cell, // S, M, Ø
        0,                                                           // file: the rest
        64, 72, 52,                                                  // res, align, pan
        60, 160, 60,                                                 // low slope, cut, high slope
        52                                                           // channels
    };

    /** The colour bar at the head of a row, as PHONICS marks the microphone in front. */
    constexpr int barWidth = 3;

    /** The formats the loader reads, written once: the browser's filter and the
        drop target's test are the same list, and two copies of it is one format
        that can be added to the menu and not to the drag. */
    const juce::String audioExtensions { "wav;aiff;aif;flac;ogg;mp3" };

    juce::String audioWildcards()
    {
        return "*." + audioExtensions.replace (";", ";*.");
    }

    bool isAudioFile (const juce::File& file)
    {
        return file.hasFileExtension (audioExtensions);
    }

    /** A drop from inside the window carries a path as its description. Checked for
        being one before it is made into a juce::File, which asserts on anything that is
        not absolute -- and the description is whatever the drag source chose to put
        there. */
    juce::File droppedFile (const juce::var& description)
    {
        const auto path = description.toString();

        return juce::File::isAbsolutePath (path) ? juce::File (path) : juce::File();
    }
}

//==============================================================================
std::array<juce::Rectangle<int>, IrStripControl::numColumns> IrStripControl::columnsWithin (juce::Rectangle<int> row)
{
    auto fixed = 0;

    for (const auto width : columnWidths)
        fixed += width;

    const auto file = juce::jmax (0, row.getWidth() - fixed - cell * (numColumns - 1));

    std::array<juce::Rectangle<int>, numColumns> columns;

    for (size_t i = 0; i < columns.size(); ++i)
    {
        columns[i] = row.removeFromLeft (i == (size_t) fileColumn ? file : columnWidths[i]);
        row.removeFromLeft (cell);
    }

    return columns;
}

IrStripControl::IrStripControl (PluginProcessor& processor, int slotIndex)
    : processorRef (processor),
      slot (slotIndex),
      alignBox (*processor.getAPVTS().getParameter (ParamID::align[(size_t) slotIndex])),
      panBox (*processor.getAPVTS().getParameter (ParamID::pan[(size_t) slotIndex]))
{
    buildStateButtons();
    buildFileControls();
    buildValueControls();
    buildCutControls();

    applyColours();
}

void IrStripControl::buildStateButtons()
{
    auto& state = processorRef.getAPVTS();
    const auto index = (size_t) slot;

    // Each lights in its own colour rather than the accent: the three mean different
    // things, and a row of three accent rules would say only "something is on".
    const std::array<std::tuple<Ui::Toggle*, juce::String, Theme::Role>, 3> states {{
        { &soloButton,  "S",                                 Theme::Role::solo },
        { &muteButton,  "M",                                 Theme::Role::mute },
        { &phaseButton, juce::String::fromUTF8 ("\xc3\x98"), Theme::Role::phase },
    }};

    for (const auto& [button, glyph, role] : states)
    {
        button->setGlyph (glyph);
        button->setLitRole (role);
        button->setClickingTogglesState (true);
        button->setTooltip (button->getName());
        addAndMakeVisible (button);
    }

    stateAttachments[0] = std::make_unique<juce::ButtonParameterAttachment> (
        *state.getParameter (ParamID::solo[index]), soloButton);
    stateAttachments[1] = std::make_unique<juce::ButtonParameterAttachment> (
        *state.getParameter (ParamID::mute[index]), muteButton);
    stateAttachments[2] = std::make_unique<juce::ButtonParameterAttachment> (
        *state.getParameter (ParamID::phase[index]), phaseButton);
}

void IrStripControl::buildFileControls()
{
    fileButton.setTooltip ("Load a cabinet response. Files can be drag-and-dropped.");
    fileButton.onClick = [this] { chooseFile(); };

    // The name on the left in the page's mono, as every value is set; LOAD… on the right in the
    // label grey, so the field says what a click on it does whatever it holds. A missing
    // file is named in the error red: the session still holds a path that leads nowhere.
    fileButton.painter = [this] (juce::Graphics& g, juce::Rectangle<float> area, bool hovered, bool down)
    {
        Ui::drawField (g, area, hovered, down);

        const auto load = juce::String ("LOAD") + juce::String::fromUTF8 ("\xe2\x80\xa6");
        const auto loadFont = Ui::spaced (Ui::medium (7.5f), 0.8f);
        const auto loadWidth = juce::GlyphArrangement::getStringWidth (loadFont, load) + 8.0f;

        auto inner = area.reduced (8.0f, 0.0f);
        Ui::text (g, load, inner.removeFromRight (loadWidth), loadFont, Theme::phDim(), juce::Justification::centredRight);

        Ui::text (g, shownName, inner, Ui::mono (7.5f), nameMissing ? Theme::error() : Theme::phInk(),
                  juce::Justification::centredLeft);
    };

    addAndMakeVisible (fileButton);

    // The house cross, drawn from the icon set rather than set as a multiplication sign:
    // a typeface's glyph is whatever weight and proportion that face gives it, where the
    // artwork matches the other icons in the window. A field like the switches beside it,
    // its cross in the discard red: a row is only shown while there is something in it to
    // throw away.
    clearButton.setTooltip ("Remove the cabinet response.");
    clearButton.painter = [this] (juce::Graphics& g, juce::Rectangle<float> area, bool hovered, bool down)
    {
        Ui::drawField (g, area, hovered, down, Theme::discard());

        if (crossIcon != nullptr)
            crossIcon->drawWithin (g, area.withSizeKeepingCentre (9.0f, 9.0f), juce::RectanglePlacement::centred, 1.0f);
    };

    clearButton.onClick = [this]
    {
        processorRef.unloadImpulseResponse (slot);
        refresh();
    };
    addAndMakeVisible (clearButton);
}

void IrStripControl::buildValueControls()
{
    alignBox.setTooltip ("Delays this cabinet against the others, in milliseconds.");
    panBox.setTooltip ("Places this cabinet in the stereo field.");

    resolutionButton.setTooltip ("Normal : 2048 samples\n"
                                 "High : 8192 samples\n"
                                 "Ultra : 52000 samples");

    resolutionButton.onClick = [this]
    {
        // Through the choice parameter's own index rather than through its normalised
        // value: three settings do not divide the zero-to-one range into anything that
        // survives being converted back by hand.
        if (auto* choice = dynamic_cast<juce::AudioParameterChoice*> (
                processorRef.getAPVTS().getParameter (ParamID::resolution[(size_t) slot])))
        {
            const auto next = Parameters::nextResolution (choice->getIndex());

            choice->beginChangeGesture();
            choice->setValueNotifyingHost (choice->convertTo0to1 ((float) next));
            choice->endChangeGesture();
        }

        refresh();
    };

    for (auto* control : std::initializer_list<juce::Component*> { &alignBox, &resolutionButton, &panBox })
        addAndMakeVisible (control);
}

void IrStripControl::buildCutControls()
{
    auto& state = processorRef.getAPVTS();
    const auto index = (size_t) slot;

    cutRange.setAccentColour (colour());
    cutRange.onDragged = [this] (auto handle, auto hz) { setCut (handle, hz); };
    cutRange.onGesture = [this] (auto handle, auto starting) { beginCutGesture (handle, starting); };
    addAndMakeVisible (cutRange);

    for (auto* box : { &lowSlope, &highSlope })
    {
        // Filled here, not by the attachment. A ComboBox attachment syncs the selection
        // and assumes the items are already there -- give it an empty box and it selects
        // nothing, which draws as a chevron with no word beside it and reads as a
        // rendering fault rather than a missing list.
        for (const auto slope : Parameters::slopes)
            box->addItem (juce::String (slope), slope);

        box->setTooltip ("Sets the slope of the cut, in decibels per octave.");
        box->setWantsKeyboardFocus (false);
        addAndMakeVisible (box);
    }

    lowSlopeAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (
        state, ParamID::lowCutSlope[index], lowSlope);
    highSlopeAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (
        state, ParamID::highCutSlope[index], highSlope);
}

IrStripControl::~IrStripControl() = default;

void IrStripControl::applyColours()
{
    // Re-read from the binary and tinted here, not in the constructor: tinting writes the
    // colour into the drawable, so a second pass would colour the result of the first.
    crossIcon = Assets::drawable ("xmark-solid-full.svg");

    if (crossIcon != nullptr)
        Assets::tint (*crossIcon, Theme::discard());

    cutRange.setAccentColour (colour());

    // The resolution switch only redraws when the tier moves, so forgetting which tier
    // is showing is what makes it take the new colours.
    shownResolution = -1;
    refresh();
    repaint();
}

//==============================================================================
void IrStripControl::refresh()
{
    const auto loaded = processorRef.isSlotLoaded (slot);
    const auto name = processorRef.getResponseName (slot);

    // A slot whose file has gone missing is named as missing rather than dropped from the
    // table: the path is still in the session, and an empty slot would be a lie that costs
    // somebody an hour of wondering where their cabinet went.
    const auto stored = storedPath();
    const auto text = loaded ? name : stored.isNotEmpty() ? "Missing: " + juce::File (stored).getFileName() : juce::String();

    // Blank rather than "MONO" when there is nothing loaded: an empty slot is not a
    // mono one, and a badge on it would be answering a question nobody asked.
    const auto channels = loaded ? juce::String (processorRef.getResponseChannels (slot) > 1 ? "STEREO" : "MONO")
                                 : juce::String();

    const auto missing = ! loaded && stored.isNotEmpty();

    if (text != shownName || channels != shownChannels || missing != nameMissing)
    {
        shownName = text;
        shownChannels = channels;
        nameMissing = missing;
        fileButton.repaint();
        repaint();
    }

    auto& apvts = processorRef.getAPVTS();

    cutRange.setRange (apvts.getRawParameterValue (ParamID::lowCut[(size_t) slot])->load(),
                       apvts.getRawParameterValue (ParamID::highCut[(size_t) slot])->load());

    const auto tier = juce::jlimit (0, (int) Parameters::resolutions.size() - 1,
                                    (int) apvts.getRawParameterValue (ParamID::resolution[(size_t) slot])->load());

    if (tier != shownResolution)
    {
        shownResolution = tier;

        resolutionButton.setGlyph (Ui::upper (Parameters::resolutionNames[(size_t) tier]));

        // Three looks for three settings. NORMAL is unlit, as every switch at rest is;
        // HIGH lights in the accent every other lit control does; ULTRA in its own green,
        // because it is not simply more of the same -- it is past a second of response,
        // which is a reverb rather than a cabinet and costs the convolution accordingly.
        resolutionButton.setToggleState (tier > 0, juce::dontSendNotification);

        if (tier == 2)
            resolutionButton.setLitRole (Theme::Role::ultra);
        else
            resolutionButton.clearLitRole();

        resolutionButton.repaint();
    }
}

juce::RangedAudioParameter* IrStripControl::cutParameter (CutRangeSlider::Handle handle) const
{
    const auto index = (size_t) slot;

    return processorRef.getAPVTS().getParameter (handle == CutRangeSlider::Handle::low
                                                     ? ParamID::lowCut[index]
                                                     : ParamID::highCut[index]);
}

void IrStripControl::setCut (CutRangeSlider::Handle handle, float hz)
{
    if (auto* parameter = cutParameter (handle))
    {
        parameter->setValueNotifyingHost (parameter->convertTo0to1 (hz));

        // Led rather than waited for: the poll that would otherwise move the handle
        // runs at thirty a second, and a handle that lags the pointer by a frame feels
        // like a handle that is stuck.
        refresh();
    }
}

void IrStripControl::beginCutGesture (CutRangeSlider::Handle handle, bool starting)
{
    if (auto* parameter = cutParameter (handle))
    {
        if (starting)
            parameter->beginChangeGesture();
        else
            parameter->endChangeGesture();
    }
}

void IrStripControl::chooseFile()
{
    // Where this slot's own file lives if it has one, and otherwise wherever the last
    // one came from -- which is nearly always the same folder, because cabinets are
    // loaded a set at a time. Starting every empty slot at Music meant navigating back
    // to the same place four times over.
    const auto existing = processorRef.getResponseFile (slot);

    auto startIn = existing.existsAsFile() ? existing.getParentDirectory()
                                           : processorRef.getLastBrowseDirectory();

    if (! startIn.isDirectory())
        startIn = juce::File::getSpecialLocation (juce::File::userMusicDirectory);

    chooser = std::make_unique<juce::FileChooser> ("Load a cabinet response", startIn,
                                                  audioWildcards());

    chooser->launchAsync (juce::FileBrowserComponent::openMode
                              | juce::FileBrowserComponent::canSelectFiles,
                          [this] (const juce::FileChooser& browser)
                          {
                              const auto file = browser.getResult();

                              if (! file.existsAsFile())
                                  return;

                              processorRef.setLastBrowseDirectory (file.getParentDirectory());
                              load (file);
                          });
}

void IrStripControl::load (const juce::File& file)
{
    // A stereo cabinet capture is two microphone positions, not a stereo image. Convolve
    // both and the slot becomes two different cabinets at once, one in each ear -- which
    // sounds wide and wrong, and gives no hint that a choice was made on your behalf. So
    // the choice is put to whoever loaded it.
    if (ImpulseResponse::countChannels (file) < 2)
    {
        loadSide (file, ImpulseResponse::Side::both);
        return;
    }

    Ui::showPrompt (
        this, juce::String (JucePlugin_Name) + " import", "Impulse response is stereo",
        file.getFileName() + " is stereo.\n\nWhich channel should this slot use?",
        { "Left", "Right", "Both" },
        [safe = juce::Component::SafePointer<IrStripControl> (this), file] (int chosen)
        {
            // Closed without an answer: nothing is loaded.
            if (safe == nullptr || chosen < 0)
                return;

            safe->loadSide (file, chosen == 0   ? ImpulseResponse::Side::left
                                  : chosen == 1 ? ImpulseResponse::Side::right
                                                : ImpulseResponse::Side::both);
        });
}

void IrStripControl::loadSide (const juce::File& file, ImpulseResponse::Side side)
{
    const auto result = processorRef.loadImpulseResponse (slot, file, side);

    if (result.failed())
    {
        // The loader's own words. It knows whether the file was too long, in a format
        // this build cannot read, or simply not there, and those want different things
        // done about them.
        Ui::showPrompt (this, juce::String (JucePlugin_Name) + " import", "Could not load that response",
                                    result.getErrorMessage(), { "OK" });
    }

    refresh();
}

//==============================================================================
bool IrStripControl::isInterestedInFileDrag (const juce::StringArray& files)
{
    for (const auto& name : files)
        if (isAudioFile (juce::File (name)))
            return true;

    return false;
}

void IrStripControl::filesDropped (const juce::StringArray& files, int, int)
{
    fileHovering = false;
    repaint();

    for (const auto& name : files)
    {
        const juce::File file (name);

        if (isAudioFile (file))
        {
            load (file);
            return;
        }
    }
}

void IrStripControl::fileDragEnter (const juce::StringArray&, int, int)
{
    fileHovering = true;
    repaint();
}

void IrStripControl::fileDragExit (const juce::StringArray&)
{
    fileHovering = false;
    repaint();
}

//==============================================================================
bool IrStripControl::isInterestedInDragSource (const SourceDetails& details)
{
    return isAudioFile (droppedFile (details.description));
}

void IrStripControl::itemDropped (const SourceDetails& details)
{
    fileHovering = false;
    repaint();

    const auto file = droppedFile (details.description);

    if (isAudioFile (file))
        load (file);
}

void IrStripControl::itemDragEnter (const SourceDetails&)
{
    fileHovering = true;
    repaint();
}

void IrStripControl::itemDragExit (const SourceDetails&)
{
    fileHovering = false;
    repaint();
}

//==============================================================================
//==============================================================================
void IrStripControl::paint (juce::Graphics& g)
{
    // The row's name: a bar in the slot's colour at its head, as PHONICS marks a
    // microphone, and the cabinet's number beside it. Four rows are otherwise identical,
    // and which curve above belongs to which row is the one thing somebody has to be
    // able to answer without counting down.
    {
        auto name = cells[cabColumn].toFloat();

        g.setColour (colour());
        g.fillRect (name.removeFromLeft ((float) barWidth));

        Ui::textOnCaps (g, "CAB " + juce::String (slot + 1), name.withTrimmedLeft (8.0f),
                        Ui::spaced (Ui::medium (8.5f), 1.2f), Theme::phInk());
    }

    // STEREO or MONO, last in the row: a readout, so no box round it. Blank with nothing
    // loaded -- an empty slot is not a mono one.
    if (shownChannels.isNotEmpty())
        Ui::textOnCaps (g, shownChannels, cells[channelsColumn].toFloat(), Ui::spaced (Ui::medium (7.0f), 1.0f),
                        Theme::phDim(), juce::Justification::centred);
}

void IrStripControl::paintOverChildren (juce::Graphics& g)
{
    // A file held over the row: the row outlined in the slot's colour, so the drop says
    // where it will land.
    if (fileHovering)
    {
        g.setColour (colour());
        g.drawRect (getLocalBounds().toFloat(), 2.0f);
    }
}

void IrStripControl::resized()
{
    cells = columnsWithin (getLocalBounds());

    // The three switches are squares, the row's height on a side, a cell apart.
    {
        auto states = cells[statesColumn];

        for (auto* button : { &soloButton, &muteButton, &phaseButton })
        {
            button->setBounds (states.removeFromLeft (getHeight()));
            states.removeFromLeft (cell);
        }
    }

    // The name and its cross: the cross a square at the end, the name everything else.
    {
        auto file = cells[fileColumn];

        clearButton.setBounds (file.removeFromRight (getHeight()));
        file.removeFromRight (cell);
        fileButton.setBounds (file);
    }

    resolutionButton.setBounds (cells[resColumn]);
    alignBox.setBounds (cells[alignColumn]);
    panBox.setBounds (cells[panColumn]);

    // The slopes either side of the band they shape: the low slope by the band's low
    // end, the high by its high one.
    lowSlope.setBounds (cells[lowColumn]);
    cutRange.setBounds (cells[cutColumn]);
    highSlope.setBounds (cells[highColumn]);
}

juce::String IrStripControl::storedPath() const
{
    return processorRef.getAPVTS().state.getProperty (ParamID::fileProperty[(size_t) slot], juce::String()).toString();
}

bool IrStripControl::isOccupied() const
{
    return processorRef.isSlotLoaded (slot) || storedPath().isNotEmpty();
}

bool IrStripControl::canLoad (const juce::File& file)
{
    return isAudioFile (file);
}

juce::File IrStripControl::fileFromDrag (const juce::var& description)
{
    return droppedFile (description);
}
