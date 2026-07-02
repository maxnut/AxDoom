#include "control_scroll.hpp"
#include "doom/game.hpp"

namespace doom {

void ControlScroll::update() {
    Fixed dx = this->dx;
    Fixed dy = this->dy;

    if (control != -1) {
        Fixed height = m_game->m_map.m_sectors[control].floorheight + m_game->m_map.m_sectors[control].ceilingheight;
        Fixed delta = height - last_height;

        last_height = height;

        dx = Fixed::mul(dx, delta);
        dy = Fixed::mul(dy, delta);
    }

    if (accel) {
        vdx += dx;
        vdy += dy;
    } else {
        vdx = dx;
        vdy = dy;
    }
}

void ControlScroll::floor() {
    update();
    if (!vdx && !vdy)
        return;
    Sector& sec = m_game->m_map.m_sectors[affectee];
    sec.floor_xoffs += vdx;
    sec.floor_yoffs += vdy;
    m_game->m_dirtyOtherSectors.insert(&sec);
}

void ControlScroll::ceiling() {
    update();
    if (!vdx && !vdy)
        return;
    Sector& sec = m_game->m_map.m_sectors[affectee];
    sec.ceiling_xoffs += vdx;
    sec.ceiling_yoffs += vdy;
    m_game->m_dirtyOtherSectors.insert(&sec);
}

void ControlScroll::carry() {
    update();
    if (!vdx && !vdy)
        return;

    // killough 3/7/98: Carry things on floor
    // killough 3/20/98: use new sector list which reflects true members
    // killough 3/27/98: fix carrier bug
    // killough 4/4/98: Underwater, carry things even w/o gravity

    Sector& sec = m_game->m_map.m_sectors[affectee];
    Fixed height = sec.floorheight;
    Fixed waterheight = sec.heightsec != -1 && m_game->m_map.m_sectors[sec.heightsec].floorheight > height
        ? m_game->m_map.m_sectors[sec.heightsec].floorheight
        : Fixed(INT_MIN);

    for (SecNode* node = sec.touching_thinglist; node; node = node->m_snext) {
        Mobj* thing = node->m_thing;

        // Move objects only if on floor or underwater, non-floating, and clipped
        if (!(thing->flags & MF_NOCLIP) &&
            (!(thing->flags & MF_NOGRAVITY || thing->z > height) || thing->z < waterheight)) {
            thing->momx += dx;
            thing->momy += dy;
            thing->intflags |= MIF_SCROLLING;
        }
    }
}

void ControlScroll::side() {
    update();
    updateSideScrollerPosition(vdx, vdy);
}

}