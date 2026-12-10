#pragma once

#include "CutRangeSlider.h"
#include "Lean.h"
#include "../dsp/ImpulseResponse.h"

#include <CelineUI/Theme.h>

#include <juce_gui_basics/juce_gui_basics.h>

#include <array>
#include <memory>

class PluginProcessor;

namespace Celine
{
    //==========================================================================
    /**
        One cabinet's strip: what is loaded in it, and everything done to it.

        Four of these sit across the bottom of the window, and they are identical apart
        from which slot they address and what colour that slot is. Written once and
        given an index rather than four times over -- which is not only less to read
        but the only arrangement in which the fourth strip cannot quietly end up wired
        to the third one's parameters.

        Drawn as one row of a table, as PHONICS draws its microphones: the four rows share
        one set of columns, so a setting is read down its column across all four cabinets.
        The colour is the slot's identity, the same one its traces are drawn in above, worn
        as a bar at the head of the row and on its cut band rather than across the whole
        row: four saturated rows is a harlequin, and the point of the colour is to answer
        "which of these is the teal curve", not to decorate.
    */
    class IrStripControl : public juce::Component,
                           public juce::FileDragAndDropTarget,
                           public juce::DragAndDropTarget
    {
    public:
        IrStripControl (PluginProcessor&, int slotIndex);
        ~IrStripControl() override;

        /** Pulls the filename and the cut handles back out of the processor. Called by
            the editor's timer, because none of it moves only when this strip's own
            controls are used -- automation and a reloaded session change both. */
        void refresh();

        void paint (juce::Graphics&) override;
        void paintOverChildren (juce::Graphics&) override;
        void resized() override;

        /** One row: a field tall and a little more, so a row of four reads as the table it is
            rather than as four lines of small print under a large graph. */
        static constexpr int preferredHeight() { return Ui::Space::row + 4; }

        /** The table's columns, left to right. The editor names them over the four rows, so
            it asks for the same rectangles the row lays its controls out in. */
        enum Column { cabColumn, statesColumn, fileColumn, resColumn, alignColumn, panColumn,
                      lowColumn, cutColumn, highColumn, channelsColumn, numColumns };

        static std::array<juce::Rectangle<int>, numColumns> columnsWithin (juce::Rectangle<int> row);

        // Two kinds of drop, and they are not the same thing. A file dragged from the
        // desktop arrives as a path the operating system hands over; a cabinet dragged
        // from the library panel never leaves the window, and arrives as a description
        // this plugin wrote itself. Both end at the same load.
        bool isInterestedInFileDrag (const juce::StringArray&) override;
        void filesDropped (const juce::StringArray&, int, int) override;
        void fileDragEnter (const juce::StringArray&, int, int) override;
        void fileDragExit (const juce::StringArray&) override;

        bool isInterestedInDragSource (const SourceDetails&) override;
        void itemDropped (const SourceDetails&) override;
        void itemDragEnter (const SourceDetails&) override;
        void itemDragExit (const SourceDetails&) override;

        /** Whether this slot holds a cabinet, or the path of one that has gone missing --
            either way a row worth showing. An empty slot is drawn by the editor's drop zone
            instead, with the other empty ones, as one outline. */
        bool isOccupied() const;

        /** Whether a file is one the loader reads, and the file a drag from the library
            carries: the strip's own tests, so the drop zone accepts exactly what a strip does. */
        static bool canLoad (const juce::File&);
        static juce::File fileFromDrag (const juce::var& description);

        /** Opens the file browser to load into this slot, as its LOAD… field does. */
        void chooseFile();

        /** Loads a file into this slot, asking which side first if it is stereo. */
        void load (const juce::File&);

    private:
        /** The file the session holds for this slot, loaded or not: what tells a missing
            cabinet from an empty slot. */
        juce::String storedPath() const;

        void buildStateButtons();
        void buildFileControls();
        void buildValueControls();
        void buildCutControls();

        /** The half of `load` that actually loads, once the question has an answer. */
        void loadSide (const juce::File&, ImpulseResponse::Side);

        /** Writes one of the two cut frequencies, bracketed as a host gesture so a
            drag is recorded as one edit rather than a hundred. */
        void setCut (CutRangeSlider::Handle, float hz);
        void beginCutGesture (CutRangeSlider::Handle, bool starting);

        juce::RangedAudioParameter* cutParameter (CutRangeSlider::Handle) const;

        /** This slot's identity colour, asked for rather than held: it is a theme
            entry, and a copy taken at construction would not follow one being changed. */
        juce::Colour colour() const { return Theme::irSlot (slot); }

        /** The artwork this tints once rather than at every paint. See Theme.h. */
        void applyColours();
        void lookAndFeelChanged() override { applyColours(); }

        PluginProcessor& processorRef;
        const int slot;

        // Laid out in resized() and painted in paint(): the cells drawn rather than filled
        // by a control -- the row's name and its channel count.
        std::array<juce::Rectangle<int>, numColumns> cells;

        // The three states, as switches that light in their own colours.
        Ui::Toggle soloButton { "Solo" }, muteButton { "Mute" }, phaseButton { "Invert polarity" };

        std::array<std::unique_ptr<juce::ButtonParameterAttachment>, 3> stateAttachments;

        /** The file's name in a field, with LOAD… at its end: a click on either loads. One
            control rather than a name beside a button, so the row has room for the whole name. */
        Ui::PaintedButton fileButton { "Load" };

        /** Empties the slot. Beside Load rather than in a menu, because a cabinet you
            have decided against is something you want gone in one movement -- and
            because with four slots, "load something else over it" is not the same
            intention as "have three". */
        Ui::PaintedButton clearButton { "Empty this slot" };
        std::unique_ptr<juce::Drawable> crossIcon;

        /** The file's name, and STEREO or MONO: a slot loaded from one side of a stereo
            file convolves in mono, and without this the two are indistinguishable once
            the file has been chosen. Painted rather than labels, in the page's mono. */
        juce::String shownName, shownChannels;
        bool nameMissing = false;

        Ui::ParameterBox alignBox, panBox;

        // Between Align and Pan. Three settings that cycle in one switch rather than a list:
        // they are ordered, there are only three, and what somebody wants is usually the
        // next one up. Unlit at NORMAL, the accent at HIGH, its own green at ULTRA.
        Ui::Toggle resolutionButton { "Resolution" };

        CutRangeSlider cutRange;

        juce::ComboBox lowSlope, highSlope;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> lowSlopeAttachment,
                                                                                highSlopeAttachment;

        /** Which tier the button is showing, so `refresh` only redraws it when the
            answer has changed. */
        int shownResolution = -1;

        std::unique_ptr<juce::FileChooser> chooser;

        bool fileHovering = false;

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (IrStripControl)
    };
} // namespace Celine
