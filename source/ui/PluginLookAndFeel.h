#pragma once

#include <CelineUI/Lean/Style.h>

#include <CelineUI/Lean/LookAndFeel.h>

/**
    GALLERY's look for everything JUCE draws for it -- menus, fields, buttons, scrollbars,
    tooltips, call-outs -- which is LEAN's (CelineUI/Lean/LookAndFeel.h). The kit reaches this
    class by name for the windows it opens, so anything only GALLERY draws differently is
    overridden here.
*/
class PluginLookAndFeel : public Celine::Lean::LeanLookAndFeel
{
public:
    /** The slope boxes stand in a row of number fields, so their value is set at the
        fields' size rather than LEAN's, which is sized for a box on its own. */
    juce::Font getComboBoxFont (juce::ComboBox&) override { return Celine::Lean::medium (8.5f); }
};
