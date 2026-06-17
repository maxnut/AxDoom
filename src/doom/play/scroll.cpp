#include "scroll.hpp"
#include "doom/game.hpp"

namespace doom {

void Scroll::think() {
    if (m_kind == Kind::Control)
        return;
    updateSideScrollerPosition(dx, dy);
}

void Scroll::updateSideScrollerPosition(Fixed dx, Fixed dy) {
    if (!dx && !dy)
        return;

    Sidedef& side = m_game->m_map.m_sidedefs[affectee];
    if (!flags) {
        side.textureoffset += dx;
        side.rowoffset += dy;
    } else {
        if (flags & SCROLL_TOP) {
            side.textureoffset_top += dx;
            side.rowoffset_top += dy;
        }

        if (flags & SCROLL_MID) {
            side.textureoffset_mid += dx;
            side.rowoffset_mid += dy;
        }

        if (flags & SCROLL_BOTTOM) {
            side.textureoffset_bottom += dx;
            side.rowoffset_bottom += dy;
        }
    }
    m_game->m_dirtySidedefs.insert(&side);
}

}