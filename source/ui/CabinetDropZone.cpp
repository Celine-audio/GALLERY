#include "CabinetDropZone.h"

#include "IrStripControl.h"
#include "Lean.h"

#include <CelineUI/Theme.h>

using namespace Celine;

CabinetDropZone::CabinetDropZone()
{
    setTooltip ("Drop a cabinet response here, or click to load one.");
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
    setWantsKeyboardFocus (false);
}

void CabinetDropZone::setNothingLoaded (bool shouldSayNothingLoaded)
{
    if (nothingLoaded == shouldSayNothingLoaded)
        return;

    nothingLoaded = shouldSayNothingLoaded;
    repaint();
}

//==============================================================================
void CabinetDropZone::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();
    const auto live = hovered || dragging;

    // The outline, dashed: a place rather than a control. It lights in the accent while a
    // file is held over it or the pointer is on it, as a field's rule does when touched.
    {
        juce::Path outline;
        outline.addRectangle (bounds.reduced (0.5f));

        juce::Path dashed;
        const float dashes[] = { 4.0f, 3.0f };
        juce::PathStrokeType (1.0f).createDashedStroke (dashed, outline, dashes, 2);

        g.setColour (live ? Theme::accent() : Theme::phFaint());
        g.fillPath (dashed);
    }

    const auto hint = juce::String ("Drag a response from the library here, or click to load one");
    const auto hintFont = Ui::medium (7.5f);

    if (nothingLoaded)
    {
        const auto titleFont = Ui::spaced (Ui::heavy (8.5f), 1.6f);
        const auto middle = bounds.getCentreY();

        Ui::textOnCaps (g, "NO CABINETS LOADED", bounds.withHeight (16.0f).withCentre ({ bounds.getCentreX(), middle - 10.0f }),
                        titleFont, Theme::phInk(), juce::Justification::centred);
        Ui::textOnCaps (g, hint, bounds.withHeight (14.0f).withCentre ({ bounds.getCentreX(), middle + 11.0f }),
                        hintFont, Theme::phDim(), juce::Justification::centred);
    }
    else
    {
        // With some loaded, the rows say what the outline is for; the hint alone is enough.
        Ui::textOnCaps (g, hint, bounds, hintFont, live ? Theme::phDim() : Theme::phLabel(), juce::Justification::centred);
    }
}

void CabinetDropZone::mouseEnter (const juce::MouseEvent&)
{
    hovered = true;
    repaint();
}

void CabinetDropZone::mouseExit (const juce::MouseEvent&)
{
    hovered = false;
    repaint();
}

void CabinetDropZone::mouseUp (const juce::MouseEvent& event)
{
    if (contains (event.getPosition()) && onClicked != nullptr)
        onClicked();
}

//==============================================================================
bool CabinetDropZone::isInterestedInFileDrag (const juce::StringArray& files)
{
    for (const auto& name : files)
        if (IrStripControl::canLoad (juce::File (name)))
            return true;

    return false;
}

void CabinetDropZone::filesDropped (const juce::StringArray& files, int, int)
{
    dragging = false;
    repaint();

    for (const auto& name : files)
    {
        const juce::File file (name);

        if (IrStripControl::canLoad (file))
        {
            if (onFileDropped != nullptr)
                onFileDropped (file);

            return;
        }
    }
}

void CabinetDropZone::fileDragEnter (const juce::StringArray&, int, int)
{
    dragging = true;
    repaint();
}

void CabinetDropZone::fileDragExit (const juce::StringArray&)
{
    dragging = false;
    repaint();
}

bool CabinetDropZone::isInterestedInDragSource (const SourceDetails& details)
{
    return IrStripControl::canLoad (IrStripControl::fileFromDrag (details.description));
}

void CabinetDropZone::itemDropped (const SourceDetails& details)
{
    dragging = false;
    repaint();

    const auto file = IrStripControl::fileFromDrag (details.description);

    if (IrStripControl::canLoad (file) && onFileDropped != nullptr)
        onFileDropped (file);
}

void CabinetDropZone::itemDragEnter (const SourceDetails&)
{
    dragging = true;
    repaint();
}

void CabinetDropZone::itemDragExit (const SourceDetails&)
{
    dragging = false;
    repaint();
}
