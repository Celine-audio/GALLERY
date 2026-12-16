#pragma once

#include <CelineUI/Lean/LeanThemeRoles.h>

/*
    GALLERY's own themeable colours, added to the house list in CelineUI/ThemeRoles.h.

    Two families. The first is LEAN's (CelineUI/Lean/LeanThemeRoles.h): the neutral greys the
    page is drawn in, listed in the theme editor under Page. Every LEAN plugin has the same
    ones, so a theme written in AURA or PHONICS loads here and moves the same greys.

    The second is what only this plugin draws. The four cabinet colours are the clearest
    case: telling four responses apart is the whole job of this window, so they are as much
    a part of the theme as the greys are -- and somebody who themes the plugin and cannot
    reach them has not themed it.

    The two curves below them ship in the page's own ink and label grey, and that is
    deliberate: neither is a cabinet, and a fifth and sixth hue would put them in the set of
    four they are drawn against. Roles of their own all the same, so the labels can be
    restyled without the graph moving with them.

    The three slot states light in colours of their own rather than the accent, because they
    mean different things -- and not in the slot's colour, because solo means the same thing on
    all four cabinets.

    See CelineUI/ThemeRoles.h for the shape of an entry and for the warning about renaming.
*/
#define CELINE_PLUGIN_THEME_ROLES(X)                                                    \
    CELINE_LEAN_THEME_ROLES (X, "Page")                                                 \
                                                                                        \
    X (irTeal,      "Cabinet 1",           "Cabinets",   0xff3ecfc0)                    \
    X (irRed,       "Cabinet 2",           "Cabinets",   0xffe25a5a)                    \
    X (irPurple,    "Cabinet 3",           "Cabinets",   0xff6f7ceb)                    \
    X (irGold,      "Cabinet 4",           "Cabinets",   0xffe0b64a)                    \
                                                                                        \
    X (blendCurve,  "Blend of the four",   "Curves",     0xfff5f5f5)                    \
    X (outputCurve, "What comes out",      "Curves",     0xff737373)                    \
                                                                                        \
    X (solo,        "Solo",                "Slot state", 0xffe3d27a)                    \
    X (mute,        "Mute",                "Slot state", 0xffe08a8a)                    \
    X (phase,       "Polarity",            "Slot state", 0xff8fc4a0)                    \
    X (discard,     "Discard",             "Slot state", 0xffd9534f)                    \
    X (ultra,       "Top resolution",      "Slot state", 0xff86c99a)

/** LEAN's values for the house's shared roles, so the kit's drawing wears the page's greys. */
#define CELINE_PLUGIN_SHARED_ROLE_VALUES(X) CELINE_LEAN_SHARED_ROLE_VALUES (X)
