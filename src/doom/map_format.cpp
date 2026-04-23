#include "map_format.hpp"
#include "doom/fixed.hpp"
#include "doom/info.hpp"

namespace doom {

DoomMapFormat::DoomMapFormat() {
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
        return
        (bbox.m_box[BOXBOTTOM] > ld.v1->m_y) == (p = bbox.m_box[BOXTOP] > ld.v1->m_y) ?
            p ^ (ld.dx < 0) : -1;
        case ST_VERTICAL:
        return
            (bbox.m_box[BOXLEFT] < ld.v1->m_x) == (p = bbox.m_box[BOXRIGHT] < ld.v1->m_x) ?
            p ^ (ld.dy < 0) : -1;
        case ST_POSITIVE:
        return
            pointOnLineSide(bbox.m_box[BOXRIGHT], bbox.m_box[BOXBOTTOM], ld) ==
            (p = pointOnLineSide(bbox.m_box[BOXLEFT], bbox.m_box[BOXTOP], ld)) ? p : -1;
        case ST_NEGATIVE:
        return
            (pointOnLineSide(bbox.m_box[BOXLEFT], bbox.m_box[BOXBOTTOM], ld)) ==
            (p = pointOnLineSide(bbox.m_box[BOXRIGHT], bbox.m_box[BOXTOP], ld)) ? p : -1;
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
        return (node.dy ^ x) < 0;  // (left is negative)
    return Fixed::mul(y, node.dx>>FRACBITS) >= Fixed::mul(node.dy>>FRACBITS, x);
}

int DoomMapFormat::pointOnLineSide(Fixed x, Fixed y, const Linedef& line) {
    return
        !line.dx ? x <= line.v1->m_x ? line.dy > 0 : line.dy < 0 :
        !line.dy ? y <= line.v1->m_y ? line.dx < 0 : line.dx > 0 :
        Fixed::mul(y-line.v1->m_y, line.dx>>FRACBITS) >=
        Fixed::mul(line.dy>>FRACBITS, x-line.v1->m_x);
}

}