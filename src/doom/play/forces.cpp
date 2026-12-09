#include "forces.hpp"
#include "doom/map_types.hpp"
#include "doom/game.hpp"
#include "doom/map_iterators.hpp"

namespace doom {

/////////////////////////////
//
// This is where abnormal friction is applied to objects in the sectors.
// A friction thinker has been spawned for each sector where less or
// more friction should be applied. The amount applied is proportional to
// the length of the controlling linedef.

void Friction::think() {
    if (m_game->hasCompatibility() || !m_game->m_variableFriction) return;

    Sector& sec = m_game->m_map.m_sectors[affectee];

    // Be sure the special sector type is still turned on. If so, proceed.
    // Else, bail out; the sector type has been changed on us.

    if (!(sec.flags & SECF_FRICTION)) return;

    // Assign the friction value to players on the floor, non-floating,
    // and clipped. Normally the object's friction value is kept at
    // ORIG_FRICTION and this thinker changes it for icy or muddy floors.

    // In Phase II, you can apply friction to Things other than players.

    // When the object is straddling sectors with the same
    // floorheight that have different frictions, use the lowest
    // friction value (muddy has precedence over icy).

    const SecNode* node = sec.touching_thinglist; // things touching this sector
    while (node) {
        Mobj* thing = node->m_thing;
        if (thing->player && !(thing->flags & (MF_NOGRAVITY | MF_NOCLIP)) && thing->z <= sec.floorheight) {
            if ((thing->friction == ORIG_FRICTION) || // normal friction?
                (friction < thing->friction)) {
                thing->friction = friction;
                thing->movefactor = movefactor;
            }
        }
        node = node->m_snext;
    }
}

void Pusher::think() {
    if (!m_game->m_allowPushers) return;

    Sector& sec = m_game->m_map.m_sectors[this->affectee];
    auto& map = m_game->m_map;

    // Be sure the special sector type is still turned on. If so, proceed.
    // Else, bail out; the sector type has been changed on us.

    if (!(sec.flags & SECF_PUSH)) return;

    // For constant pushers (wind/current) there are 3 situations:
    //
    // 1) Affected Thing is above the floor.
    //
    //    Apply the full force if wind, no force if current.
    //
    // 2) Affected Thing is on the ground.
    //
    //    Apply half force if wind, full force if current.
    //
    // 3) Affected Thing is below the ground (underwater effect).
    //
    //    Apply no force if wind, full force if current.

    if (this->type == Type::p_push) {
        // Seek out all pushable things within the force radius of this
        // point pusher. Crosses sectors, so use blockmap.

        map.m_tmPusher = this; // MT_PUSH/MT_PULL point source
        int radius = this->radius; // where force goes to zero
        map.m_tmBbox[BOXTOP] = this->y + radius;
        map.m_tmBbox[BOXBOTTOM] = this->y - radius;
        map.m_tmBbox[BOXRIGHT] = this->x + radius;
        map.m_tmBbox[BOXLEFT] = this->x - radius;

        int xl = map.getSafeBlockX(map.m_tmBbox[BOXLEFT] - map.m_blockmap.m_xOrigin - MAXRADIUS);
        int xh = map.getSafeBlockX(map.m_tmBbox[BOXRIGHT] - map.m_blockmap.m_xOrigin + MAXRADIUS);
        int yl = map.getSafeBlockY(map.m_tmBbox[BOXBOTTOM] - map.m_blockmap.m_yOrigin - MAXRADIUS);
        int yh = map.getSafeBlockY(map.m_tmBbox[BOXTOP] - map.m_blockmap.m_yOrigin + MAXRADIUS);
        for (int bx = xl; bx <= xh; bx++) {
            for (int by = yl; by <= yh; by++) {
                map.blockThingsIterator(bx, by, [&](Mobj* m) { return map.ITPushThing(m); });
            }
        }
        return;
    }

    // constant pushers p_wind and p_current
    int ht;
    int xspeed, yspeed;

    if (sec.heightsec != -1) // special water sector?
        ht = map.m_sectors[sec.heightsec].floorheight;
    SecNode* node = sec.touching_thinglist; // things touching this sector
    for (; node; node = node->m_snext) {
        Mobj* thing = node->m_thing;
        if (!thing->player || (thing->flags & (MF_NOGRAVITY | MF_NOCLIP))) continue;
        if (this->type == Type::p_wind) {
            if (sec.heightsec == -1) // NOT special water sector
                if (thing->z > thing->floorz) // above ground
                {
                    xspeed = this->x_mag; // full force
                    yspeed = this->y_mag;
                } else // on ground
                {
                    xspeed = (this->x_mag) >> 1; // half force
                    yspeed = (this->y_mag) >> 1;
                }
            else // special water sector
            {
                if (thing->z > ht) // above ground
                {
                    xspeed = this->x_mag; // full force
                    yspeed = this->y_mag;
                } else if (thing->player->viewz < ht) // underwater
                    xspeed = yspeed = 0; // no force
                else // wading in water
                {
                    xspeed = (this->x_mag) >> 1; // half force
                    yspeed = (this->y_mag) >> 1;
                }
            }
        } else // p_current
        {
            if (sec.heightsec == -1) // NOT special water sector
                if (thing->z > sec.floorheight) // above ground
                    xspeed = yspeed = 0; // no force
                else // on ground
                {
                    xspeed = this->x_mag; // full force
                    yspeed = this->y_mag;
                }
            else // special water sector
                if (thing->z > ht) // above ground
                    xspeed = yspeed = 0; // no force
                else // underwater
                {
                    xspeed = this->x_mag; // full force
                    yspeed = this->y_mag;
                }
        }
        thing->momx += xspeed << (FRACBITS - PUSH_FACTOR);
        thing->momy += yspeed << (FRACBITS - PUSH_FACTOR);
        thing->intflags |= MIF_SCROLLING;
    }
}

}