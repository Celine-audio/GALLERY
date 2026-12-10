#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>

namespace Celine
{
    /**
        Where the cabinets that are not loaded yet go: one dashed outline under the loaded
        rows, standing for every empty slot at once, rather than a row of idle controls per
        slot. Four rows of switches and fields for nothing is a table of settings for
        cabinets that do not exist; an outline is a place to put one.

        With nothing loaded at all it says so, and how to fix it. A file dropped on it, from
        the desktop or from the library, loads into the first empty slot; a click opens the
        browser for that slot. Which slot that is, and the loading, are the editor's.
    */
    class CabinetDropZone : public juce::Component,
                            public juce::SettableTooltipClient,
                            public juce::FileDragAndDropTarget,
                            public juce::DragAndDropTarget
    {
    public:
        CabinetDropZone();

        /** Whether every slot is empty, which is when the outline carries its heading. */
        void setNothingLoaded (bool);
        bool isNothingLoaded() const noexcept { return nothingLoaded; }

        std::function<void (const juce::File&)> onFileDropped;
        std::function<void()> onClicked;

        void paint (juce::Graphics&) override;
        void mouseEnter (const juce::MouseEvent&) override;
        void mouseExit (const juce::MouseEvent&) override;
        void mouseUp (const juce::MouseEvent&) override;

        bool isInterestedInFileDrag (const juce::StringArray&) override;
        void filesDropped (const juce::StringArray&, int, int) override;
        void fileDragEnter (const juce::StringArray&, int, int) override;
        void fileDragExit (const juce::StringArray&) override;

        bool isInterestedInDragSource (const SourceDetails&) override;
        void itemDropped (const SourceDetails&) override;
        void itemDragEnter (const SourceDetails&) override;
        void itemDragExit (const SourceDetails&) override;

    private:
        bool nothingLoaded = true, hovered = false, dragging = false;

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (CabinetDropZone)
    };
} // namespace Celine
