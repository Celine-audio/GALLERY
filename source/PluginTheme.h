// GALLERY's own colour accessors, included inside namespace Celine::Theme by
// CelineUI/Theme.h. The roles behind them are declared in PluginThemeRoles.h.
//
// No include guard and no includes of its own: this is a fragment, included at one
// point inside a namespace, and anything it needs is already there.

//======================================================================
// The page: LEAN's greys, Theme::phPage(), Theme::phInk() and the rest.

#include <CelineUI/Lean/LeanTheme.h>

//======================================================================
// The four impulse responses, by identity.
//
// Not decoration. A cab loader's whole job is telling four responses apart -- on the
// spectrum, on the waveform, and in the strip that controls them -- so a slot's colour is
// its name, and the four are chosen to stay distinct from each other rather than to
// flatter the palette. On LEAN's greys they are the only saturated things on the page
// besides the accent, which is what lets them carry that.

inline juce::Colour irTeal() { return colour (Role::irTeal); }
inline juce::Colour irRed()  { return colour (Role::irRed); }
inline juce::Colour irPurple() { return colour (Role::irPurple); }
inline juce::Colour irGold() { return colour (Role::irGold); }

/** Slot 0 to 3, in the order they appear across the window. Out of range answers gold
    rather than asserting: a wrong hue is a better failure than a missing trace.

    The role rather than the colour, for anything that has to *keep* it: a control handed
    the colour has a snapshot, and a theme change will not reach it. */
inline Role irSlotRole (int index)
{
    switch (index)
    {
        case 0:  return Role::irTeal;
        case 1:  return Role::irRed;
        case 2:  return Role::irPurple;
        default: return Role::irGold;
    }
}

inline juce::Colour irSlot (int index) { return colour (irSlotRole (index)); }

//======================================================================
// The two things on the graph that are not cabinets. Both ship in the page's own ink
// rather than in a fifth and sixth hue: they are what the four are read against, so they
// must not join the set of four.

/** The four cabinets summed, as the plugin actually blends them. */
inline juce::Colour blendCurve() { return colour (Role::blendCurve); }

/** The spectrum leaving the plugin, drawn behind everything as a filled solid -- grey and
    low: it is the ground, not a reading. */
inline juce::Colour outputCurve() { return colour (Role::outputCurve); }

//======================================================================
// The states a slot can be put into, which light the same way in every strip. Not the
// slot's own colour: solo means the same thing on all four, and colouring it by slot would
// say the opposite. Each lights a switch's glyph and rule, as LEAN lights everything.

inline juce::Colour solo()  { return colour (Role::solo); }
inline juce::Colour mute()  { return colour (Role::mute); }
inline juce::Colour phase() { return colour (Role::phase); }

/** The switch that throws a slot's cabinet away. Lit only while there is something to
    throw: a discard control that is always red is a warning nobody reads by the second day. */
inline juce::Colour discard() { return colour (Role::discard); }

/** The top of the resolution button, where the setting costs something worth noticing. A
    soft green rather than a louder colour: it marks the setting as different from the two
    below it, not as a warning -- there is nothing wrong with being on it, it is only
    expensive. HIGH lights in the ordinary accent. */
inline juce::Colour ultra() { return colour (Role::ultra); }
