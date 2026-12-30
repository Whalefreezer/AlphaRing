#include "groundhog.h"

namespace GroundHog::Entry::Extra { bool PaintGrid(); }

namespace GroundHog::Entry::Splitscreen {
    EntryFeature("Halo 2 Anniversary MP split-screen bars", OFFSET_GROUNDHOG_PF_DRAW_SPLITSCREEN_BARS);

    // The lines between the views.
    GroundHogSplitscreenEntry(entry_bars, OFFSET_GROUNDHOG_PF_DRAW_SPLITSCREEN_BARS, void, draw_bars) {
        if (Extra::PaintGrid()) return; // more than four players (extra/Views.cpp)
        ((draw_bars_t)entry_bars.m_pOriginal)();
    }
}
