#include "map_format.hpp"
#include "doom/fixed.hpp"
#include "doom/info.hpp"
#include "doom/game.hpp"
#include "doom/specials.hpp"

namespace doom {

DoomMapFormat::DoomMapFormat(Game* game)
    : MapFormat(game) {
    zdoom = false;
    hexen = false;
    polyobjs = false;
    acs = false;
    thing_id = false;
    sndseq = false;
    animdefs = false;
    doublesky = false;
    map99 = false;
    generalized_mask = ~31;
    switch_activation = 0; // not used
    // mapthing_size = sizeof(doom_mapthing_t);
    // maplinedef_size = sizeof(doom_maplinedef_t);
    mt_push = MT_PUSH;
    mt_pull = MT_PULL;
    dn_polyanchor = -1;
    dn_polyspawn_start = -1;
    dn_polyspawn_hurt = -1;
    dn_polyspawn_end = -1;
    visibility = VF_DOOM;
}

int MapFormat::boxOnLineSide(BoundingBox& bbox, const Linedef& ld) {
    switch (ld.slopetype) {
        int p;
    default: // shut up compiler warnings -- killough
    case ST_HORIZONTAL:
        return (bbox.m_box[BOXBOTTOM] > ld.v1->m_y) == (p = bbox.m_box[BOXTOP] > ld.v1->m_y) ? p ^ (ld.dx < 0) : -1;
    case ST_VERTICAL:
        return (bbox.m_box[BOXLEFT] < ld.v1->m_x) == (p = bbox.m_box[BOXRIGHT] < ld.v1->m_x) ? p ^ (ld.dy < 0) : -1;
    case ST_POSITIVE:
        return pointOnLineSide(bbox.m_box[BOXRIGHT], bbox.m_box[BOXBOTTOM], ld) ==
                (p = pointOnLineSide(bbox.m_box[BOXLEFT], bbox.m_box[BOXTOP], ld))
            ? p
            : -1;
    case ST_NEGATIVE:
        return (pointOnLineSide(bbox.m_box[BOXLEFT], bbox.m_box[BOXBOTTOM], ld)) ==
                (p = pointOnLineSide(bbox.m_box[BOXRIGHT], bbox.m_box[BOXTOP], ld))
            ? p
            : -1;
    }
}

int DoomMapFormat::pointOnSide(Fixed x, Fixed y, const Node& node) {
    if (!node.dx)
        return x <= node.x ? node.dy > 0 : node.dy < 0;

    if (!node.dy)
        return y <= node.y ? node.dx < 0 : node.dx > 0;

    x -= node.x;
    y -= node.y;

    // Try to quickly decide by looking at sign bits.
    if ((node.dy ^ node.dx ^ x ^ y) < 0)
        return (node.dy ^ x) < 0; // (left is negative)
    return Fixed::mul(y, node.dx >> FRACBITS) >= Fixed::mul(node.dy >> FRACBITS, x);
}

int DoomMapFormat::pointOnLineSide(Fixed x, Fixed y, const Linedef& line) {
    return !line.dx ? x <= line.v1->m_x ? line.dy > 0 : line.dy < 0
        : !line.dy
        ? y <= line.v1->m_y ? line.dx < 0 : line.dx > 0
        : Fixed::mul(y - line.v1->m_y, line.dx >> FRACBITS) >= Fixed::mul(line.dy >> FRACBITS, x - line.v1->m_x);
}

void DoomMapFormat::iterateSpechit(Mobj* thing, Fixed oldx, Fixed oldy) {
    auto& map = m_game->m_map;
    for (auto& line : map.m_specHits) {
        if (line->special) { // see if the line was crossed
            int oldside = pointOnLineSide(oldx, oldy, *line);
            if (oldside != pointOnLineSide(thing->x, thing->y, *line)) {
                crossSpecialLine(line, oldside, thing, false);
            }
        }
    }
}

void DoomMapFormat::crossSpecialLine(Linedef* line, int side, Mobj* thing, bool bossaction) {
    // TODO cross special line
}

int DoomMapFormat::pointOnDivlineSide(Fixed x, Fixed y, const Divline& line) {
    return !line.m_dx ? x <= line.m_x ? line.m_dy > 0 : line.m_dy < 0
        : !line.m_dy  ? y <= line.m_y ? line.m_dx < 0 : line.m_dx > 0
        : (line.m_dy ^ line.m_dx ^ (x -= line.m_x) ^ (y -= line.m_y)) < 0
        ? (line.m_dy ^ x) < 0
        : Fixed::mul(y >> 8, line.m_dx >> 8) >= Fixed::mul(line.m_dy >> 8, x >> 8);
}

bool DoomMapFormat::mobjInSpecialSector(Mobj* mobj) {
    if (m_game->isMBF21()) {
        Player* player = dyn_cast<Player>(mobj);
        Sector* sector = mobj->subsector->sector;

        if (sector->special & KILL_MONSTERS_MASK && mobj->z == mobj->floorz && !player &&
            mobj->flags & MF_SHOOTABLE && !(mobj->flags & MF_FLOAT)) {
            mobj->dealDamage(nullptr, nullptr, 10000);

            // must have been removed
            if (mobj->isMarkedForDeletion())
                return true;
        }
    }

    return false;
}

void DoomMapFormat::playerThrust(Player* player, Angle angle, Fixed move) {
    player->momx += Fixed::mul(move, m_game->m_fineCosine[angle]);
    player->momy += Fixed::mul(move, m_game->m_fineSine[angle]);
}

}