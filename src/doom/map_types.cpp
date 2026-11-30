#include "map_types.hpp"
#include "map.hpp"
#include "unchanged/m_swap.hpp"
#include "utils.hpp"
#include "wad_manager.hpp"
#include "game.hpp"
#include <cmath>

namespace doom {

Vertex::Vertex(const wad::Vertex& vertex) {
    m_x = LittleShort(vertex.m_xPosition) << FRACBITS;
    m_y = LittleShort(vertex.m_yPosition) << FRACBITS;
}

Sector::Sector(const wad::Sector& sector) {
    floorheight = LittleShort(sector.m_floorHeight) << FRACBITS;
    ceilingheight = LittleShort(sector.m_ceilingHeight) << FRACBITS;
    lightlevel = LittleShort(sector.m_lightLevel);
    special = LittleShort(sector.m_special);
    tag = LittleShort(sector.m_tag);
    if (sector.m_floorTextureName != "-") floorpic = WadManager::get()->getFlatTexture(sector.m_floorTextureName);
    if (sector.m_ceilingTextureName != "-") ceilingpic = WadManager::get()->getFlatTexture(sector.m_ceilingTextureName);
}

void Sector::addLine(Linedef* line) {
    m_lines.push_back(line);
    blockbox.add(line->v1->m_x, line->v1->m_y);
    blockbox.add(line->v2->m_x, line->v2->m_y);
}

static const Damage no_damage = {0};

void Sector::resetSpecial() {
    special = 0;
    damage = no_damage;
    flags &= ~SECF_TRANSFERMASK;
}

void Sector::transferSpecial(NewSpecial& newSpecial) {
    special = newSpecial.special;
    damage = newSpecial.damage;
    flags &= ~SECF_TRANSFERMASK;
    flags |= newSpecial.flags & SECF_TRANSFERMASK;
}

void Sector::copySpecial(Sector& other) {
    special = other.special;
    damage = other.damage;
    flags &= ~SECF_TRANSFERMASK;
    flags |= other.flags & SECF_TRANSFERMASK;
}

static float GetTexelDistance(int dx, int dy) {
    float fx = (float)(dx) / FRACUNIT, fy = (float)(dy) / FRACUNIT;
    return (float)((int)(0.5f + (float)std::sqrt(fx * fx + fy * fy)));
}

static int getOffset(Vertex* v1, Vertex* v2) {
    float a, b;
    int r;
    a = (float)(v1->m_x - v2->m_x) / (float)FRACUNIT;
    b = (float)(v1->m_y - v2->m_y) / (float)FRACUNIT;
    r = (int)(std::sqrt(a * a + b * b) * (float)FRACUNIT);
    return r;
}

Linedef::Linedef(const wad::Linedef& linedef, Map& map) {
    flags = (unsigned short)LittleShort(linedef.m_flags);
    special = LittleShort(linedef.m_type);
    id = LittleShort(linedef.m_sectorTag);
    special_args[0] = id; // UDMF: tag -> arg0/id split
    special_args[1] = 0;
    special_args[2] = 0;
    special_args[3] = 0;
    special_args[4] = 0;
    v1 = &map.m_vertices[(unsigned short)LittleShort(linedef.m_startVertex)];
    v2 = &map.m_vertices[(unsigned short)LittleShort(linedef.m_endVertex)];
    sidenum[0] = (unsigned short)LittleShort(linedef.m_frontSidedef);
    sidenum[1] = (unsigned short)LittleShort(linedef.m_backSidedef);

    if ((unsigned short)-1 == sidenum[0]) sidenum[0] = -1;
    if ((unsigned short)-1 == sidenum[1]) sidenum[1] = -1;

    // int filter;
    // if (mbf21) filter = (*flags & ML_RESERVED && m_game->m_comp[comp_reservedlineflag]) ? ML_VANILLA : ML_MBF21;
    // else filter = ML_BOOM;
    int filter = ML_BOOM;

    flags = flags & filter;
    activation = SPAC_NONE;

    dx = v2->m_x - v1->m_x;
    dy = v2->m_y - v1->m_y;

    // e6y
    // Rounding the wall length to the nearest integer
    // when determining length instead of always rounding down
    // There is no more glitches on seams between identical textures.
    texel_length = GetTexelDistance(dx, dy);

    slopetype = !dx ? ST_VERTICAL : !dy ? ST_HORIZONTAL : Fixed::div(dy, dx) > 0 ? ST_POSITIVE : ST_NEGATIVE;

    if (v1->m_x < v2->m_x) {
        m_bbox.m_box[BOXLEFT] = v1->m_x;
        m_bbox.m_box[BOXRIGHT] = v2->m_x;
    } else {
        m_bbox.m_box[BOXLEFT] = v2->m_x;
        m_bbox.m_box[BOXRIGHT] = v1->m_x;
    }
    if (v1->m_y < v2->m_y) {
        m_bbox.m_box[BOXBOTTOM] = v1->m_y;
        m_bbox.m_box[BOXTOP] = v2->m_y;
    } else {
        m_bbox.m_box[BOXBOTTOM] = v2->m_y;
        m_bbox.m_box[BOXTOP] = v1->m_y;
    }

    /* calculate sound origin of line to be its midpoint */
    //e6y: fix sound origin for large levels
    // no need for comp_sound test, these are only used when comp_sound = 0
    soundorg.m_x = m_bbox.m_box[BOXLEFT] / 2 + m_bbox.m_box[BOXRIGHT] / 2;
    soundorg.m_y = m_bbox.m_box[BOXTOP] / 2 + m_bbox.m_box[BOXBOTTOM] / 2;

    {
        /* cph 2006/09/30 - fix sidedef errors right away.
        * cph 2002/07/20 - these errors are fatal if not fixed, so apply them
        * in compatibility mode - a desync is better than a crash! */
        // for (int j = 0; j < 2; j++)
        // {
        //     if (sidenum[j] != NO_INDEX && sidenum[j] >= numsides)
        //     {
        //         sidenum[j] = NO_INDEX;
        //         lprintf(LO_DEBUG, "P_LoadLineDefs: linedef %d"
        //                         " has out-of-range sidedef number\n", iLineID);
        //     }
        // }

        // killough 11/98: fix common wad errors (missing sidedefs):

        if (sidenum[0] == NO_INDEX) {
            sidenum[0] = 0; // Substitute dummy sidedef for missing right side
        }

        // if ((sidenum[1] == NO_INDEX) && (flags & ML_TWOSIDED)) {
        //     // e6y
        //     // ML_TWOSIDED flag shouldn't be cleared for compatibility purposes
        //     // see CLNJ-506.LMP at https://dsdarchive.com/wads/challenj
        //     MissedBackSideOverrun(ld);
        //     if (!demo_compatibility || !EMULATE(OVERFLOW_MISSEDBACKSIDE))
        //     {
        //         flags &= ~ML_TWOSIDED;  // Clear 2s flag for missing left side
        //     }

        //     // cph - print a warning about the bug
        //     lprintf(LO_DEBUG, "P_LoadLineDefs: linedef %d"
        //             " has two-sided flag set, but no second sidedef\n", iLineID);
        // }
    }

    // killough 4/4/98: support special sidedef interpretation below
    if (sidenum[0] != NO_INDEX && special) {
        map.m_sidedefs[sidenum[0]].special = special;
    }
}

Sidedef::Sidedef(const wad::Sidedef& sidedef, Map& map) {
    textureoffset = LittleShort(sidedef.m_xOffset) << FRACBITS;
    rowoffset = LittleShort(sidedef.m_yOffset) << FRACBITS;
    scalex_top = FRACUNIT;
    scaley_top = FRACUNIT;
    scalex_mid = FRACUNIT;
    scaley_mid = FRACUNIT;
    scalex_bottom = FRACUNIT;
    scaley_bottom = FRACUNIT;

    unsigned short sector_num = LittleShort(sidedef.m_sectorNumber);
    //   if (sector_num >= map.m_sectors.size()) {
    //     lprintf(LO_DEBUG,"P_LoadSideDefs: sidedef %i has out-of-range sector num %u\n", i, sector_num);
    //     sector_num = 0;
    //   }
    sector = &map.m_sectors[sector_num];

    if (sidedef.m_upperTextureName != "-") toptexture = WadManager::get()->getWallTexture(sidedef.m_upperTextureName);
    if (sidedef.m_middleTextureName != "-") midtexture = WadManager::get()->getWallTexture(sidedef.m_middleTextureName);
    if (sidedef.m_lowerTextureName != "-") bottomtexture = WadManager::get()->getWallTexture(sidedef.m_lowerTextureName);
}

Blockmap::Blockmap(const wad::Blockmap& blockmap) {
    m_xOrigin = blockmap.m_xOrigin << FRACBITS;
    m_yOrigin = blockmap.m_yOrigin << FRACBITS;
    m_columns = (long)(LittleShort(blockmap.m_columns)) & 0xffff;
    m_rows = (long)(LittleShort(blockmap.m_rows)) & 0xffff;
    m_blocklist.resize(m_columns * m_rows);
    for (size_t i = 0; i < blockmap.m_blocklist.size(); i++) {
        m_blocklist[i].reserve(blockmap.m_blocklist[i].m_count);
        for (size_t j = 0; j < blockmap.m_blocklist[i].m_count; j++) {
            m_blocklist[i].push_back((int)blockmap.m_blocklist[i].m_lines[j]);
        }
    }
    m_blocklinks.resize(m_columns * m_rows);
    m_xNeg = (m_columns > 255 ? m_columns - 512 : -257);
    m_yNeg = (m_rows > 255 ? m_rows - 512 : -257);
}

Thing::Thing(const wad::Thing& thing) {
    tid = 0;
    x = LittleShort(thing.m_xPosition) << FRACBITS;
    y = LittleShort(thing.m_yPosition) << FRACBITS;
    height = 0;
    angle = LittleShort(thing.m_angle);
    type = LittleShort(thing.m_type);
    options = LittleShort(thing.m_flags);
    special = 0;
    special_args[0] = 0;
    special_args[1] = 0;
    special_args[2] = 0;
    special_args[3] = 0;
    special_args[4] = 0;
    gravity = FRACUNIT;
    health = FRACUNIT;
    alpha = 1.f;

    if (options & MTF_EASY) options |= MTF_SKILL1 | MTF_SKILL2;
    if (options & MTF_NORMAL) options |= MTF_SKILL3;
    if (options & MTF_HARD) options |= MTF_SKILL4 | MTF_SKILL5;
}

void Subsector::initializeDefault(const wad::Subsector& subsec, Map& map) {
    numlines = (unsigned short)LittleShort(subsec.m_numSeg);
    firstline = (unsigned short)LittleShort(subsec.m_firstSeg);
}

void Subsector::initializeV4(const wad::Subsector& subsec, Map& map) {
    // MB 2020-04-22: Fix endianess for DeePBSP V4 extended nodes
    numlines = (unsigned short)LittleShort(subsec.m_numSeg);
    firstline = LittleLong(subsec.m_firstSeg);
}

void Subsector::initializeZNodes(const wad::Subsector& subsec, Map& map) {
    firstline = LittleLong(subsec.m_firstSeg);
    numlines = LittleLong(subsec.m_numSeg);
}

void Seg::initializeDefault(const wad::Seg& seg, Map& map, size_t i) {
    unsigned short nv1 = (unsigned short)LittleShort(seg.m_startVertex);
    unsigned short nv2 = (unsigned short)LittleShort(seg.m_endVertex);

    // e6y
    // moved down for additional checks to avoid overflow
    // if wrong vertexe's indexes are in SEGS lump
    // see below for more detailed information
    //v1 = &vertexes[v1];
    //v2 = &vertexes[v2];

    // e6y: moved down, see below
    //length  = GetDistance(v2->x - v1->x, v2->y - v1->y);

    angle = (LittleShort(seg.m_angle)) << 16;
    offset = (LittleShort(seg.m_offset)) << 16;
    int nlinedef = (unsigned short)LittleShort(seg.m_linedef);

    //e6y: check for wrong indexes
    if ((unsigned)nlinedef >= (unsigned)map.m_linedefs.size()) {
        utils::abort(
            std::format("Seg::initializeDefault: seg {} references a non-existent linedef {}", i, (unsigned)nlinedef));
    }

    Linedef* ldef = &map.m_linedefs[nlinedef];
    linedef = ldef;
    int nside = LittleShort(seg.m_direction);

    //e6y: fix wrong side index
    if (nside != 0 && nside != 1) {
        // lprintf(LO_DEBUG, "P_LoadSegs: seg %d contains wrong side index %d. Replaced with 1.\n", i, side);
        nside = 1;
    }

    //e6y: check for wrong indexes
    if ((unsigned)ldef->sidenum[nside] >= (unsigned)map.m_sidedefs.size()) {
        utils::abort(std::format("Seg::initializeDefault: linedef {} for seg {} references a non-existent sidedef {}",
                                 nlinedef,
                                 i,
                                 (unsigned)ldef->sidenum[nside]));
    }

    sidedef = &map.m_sidedefs[ldef->sidenum[nside]];

    /* cph 2006/09/30 - our frontsector can be the second side of the
    * linedef, so must check for NO_INDEX in case we are incorrectly
    * referencing the back of a 1S line */
    if (ldef->sidenum[nside] != NO_INDEX) {
        frontsector = map.m_sidedefs[ldef->sidenum[nside]].sector;
    } else {
        frontsector = 0;
        // lprintf(LO_DEBUG, "P_LoadSegs: front of seg %i has no sidedef\n", i);
    }

    if (ldef->flags & ML_TWOSIDED) {
        int sidenum = ldef->sidenum[nside ^ 1];

        if (sidenum == NO_INDEX) {
            // this is wrong
            backsector = map.getSectorAtNullAddress();
        } else {
            backsector = map.m_sidedefs[sidenum].sector;
        }
    } else {
        backsector = 0;
    }

    // e6y
    // check and fix wrong references to non-existent vertexes
    // see e1m9 @ NIVELES.WAD
    // http://www.doomworld.com/idgames/index.php?id=12647
    if (nv1 >= map.m_vertices.size() || nv2 >= map.m_vertices.size()) {
        if (map.m_game->m_demoRecording) {
            utils::abort(std::format("Seg::initializeDefault: compatibility loss - seg {} references a non-existent "
                                     "vertex {}\nDemo recording on levels with invalid nodes is not allowed",
                                     i,
                                     (nv1 >= map.m_vertices.size() ? nv1 : nv2)));
        }

        if (nv1 >= map.m_vertices.size())
            spdlog::warn(
                "Seg::initializeDefault: compatibility loss - seg {} references a non-existent vertex {}", i, nv1);
        if (nv2 >= map.m_vertices.size())
            spdlog::warn(
                "Seg::initializeDefault: compatibility loss - seg {} references a non-existent vertex {}", i, nv2);

        if (sidedef == &map.m_sidedefs[linedef->sidenum[0]]) {
            v1 = map.m_linedefs[seg.m_linedef].v1;
            v2 = map.m_linedefs[seg.m_linedef].v2;
        } else {
            v1 = map.m_linedefs[seg.m_linedef].v2;
            v2 = map.m_linedefs[seg.m_linedef].v1;
        }
    } else {
        v1 = &map.m_vertices[nv1];
        v2 = &map.m_vertices[nv2];
    }

    // Recalculate seg offsets that are sometimes incorrect
    // with certain nodebuilders. Fixes among others, line 20365
    // of DV.wad, map 5
    offset = getOffset(v1, (seg.m_direction ? ldef->v2 : ldef->v1));
}

void Seg::initializeV4(const wad::Seg& seg, Map& map, size_t i) {
    int v1 = LittleLong(seg.m_startVertex);
    int v2 = LittleLong(seg.m_endVertex);
    angle = (LittleShort(seg.m_angle)) << 16;
    offset = (LittleShort(seg.m_offset)) << 16;
    int linedef = (unsigned short)LittleShort(seg.m_linedef);

    //e6y: check for wrong indexes
    if ((unsigned)linedef >= (unsigned)map.m_linedefs.size()) {
        utils::abort(
            std::format("Seg::initializeV4: seg {} references a non-existent linedef {}", i, (unsigned)linedef));
    }

    Linedef& ldef = map.m_linedefs[linedef];
    this->linedef = &ldef;
    int side = LittleShort(seg.m_direction);
    //e6y: fix wrong side index
    if (side != 0 && side != 1) {
        //   lprintf(LO_DEBUG, "P_LoadSegs_V4: seg %d contains wrong side index %d. Replaced with 1.\n", i, side);
        side = 1;
    }

    //e6y: check for wrong indexes
    if ((unsigned)ldef.sidenum[side] >= (unsigned)map.m_sidedefs.size()) {
        utils::abort(std::format("Seg::initializeV4: linedef {} for seg {} references a non-existent sidedef {}",
                                 linedef,
                                 i,
                                 (unsigned)ldef.sidenum[side]));
    }

    this->sidedef = &map.m_sidedefs[ldef.sidenum[side]];

    /* cph 2006/09/30 - our frontsector can be the second side of the
    * linedef, so must check for NO_INDEX in case we are incorrectly
    * referencing the back of a 1S line */
    if (ldef.sidenum[side] != NO_INDEX) {
        frontsector = map.m_sidedefs[ldef.sidenum[side]].sector;
    } else {
        frontsector = nullptr;
        // lprintf(LO_DEBUG, "P_LoadSegs_V4: front of seg %i has no sidedef\n", i);
    }

    if (ldef.flags & ML_TWOSIDED && ldef.sidenum[side ^ 1] != NO_INDEX)
        backsector = map.m_sidedefs[ldef.sidenum[side ^ 1]].sector;
    else
        backsector = nullptr;

    // e6y
    // check and fix wrong references to non-existent vertexes
    // see e1m9 @ NIVELES.WAD
    // http://www.doomworld.com/idgames/index.php?id=12647
    if (v1 >= map.m_vertices.size() || v2 >= map.m_vertices.size()) {
        if (map.m_game->m_demoRecording) {
            utils::abort(std::format("Seg::initializeV4: compatibility loss - seg {} references a non-existent "
                                     "vertex {}\nDemo recording on levels with invalid nodes is not allowed",
                                     i,
                                     (v1 >= map.m_vertices.size() ? v1 : v2)));
        }

        if (v1 >= map.m_vertices.size())
            spdlog::warn("Seg::initializeV4: compatibility loss - seg {} references a non-existent vertex {}", i, v1);
        if (v2 >= map.m_vertices.size())
            spdlog::warn("Seg::initializeV4: compatibility loss - seg {} references a non-existent vertex {}", i, v2);

        if (sidedef == &map.m_sidedefs[this->linedef->sidenum[0]]) {
            this->v1 = map.m_linedefs[seg.m_linedef].v1;
            this->v2 = map.m_linedefs[seg.m_linedef].v2;
        } else {
            this->v1 = map.m_linedefs[seg.m_linedef].v2;
            this->v2 = map.m_linedefs[seg.m_linedef].v1;
        }
    } else {
        this->v1 = &map.m_vertices[v1];
        this->v2 = &map.m_vertices[v2];
    }

    // Recalculate seg offsets that are sometimes incorrect
    // with certain nodebuilders. Fixes among others, line 20365
    // of DV.wad, map 5
    offset = getOffset(this->v1, (seg.m_direction ? ldef.v2 : ldef.v1));
}

void Seg::initializeZNodes(const wad::Seg& seg, Map& map, size_t i) {
    unsigned int v1 = LittleLong(seg.m_startVertex);
    unsigned int v2 = LittleLong(seg.m_endVertex);
    unsigned int linedef = (unsigned short)LittleShort(seg.m_linedef);

    //e6y: check for wrong indexes
    if ((unsigned int)linedef >= (unsigned int)map.m_linedefs.size()) {
        utils::abort(
            std::format("Seg::initializeZNodes: seg {} references a non-existent linedef {}", i, (unsigned)linedef));
    }

    Linedef& ldef = map.m_linedefs[linedef];
    this->linedef = &ldef;
    unsigned char side = seg.m_direction;

    //e6y: fix wrong side index
    if (side != 0 && side != 1) {
        // lprintf(LO_DEBUG, "P_LoadZSegs: seg %d contains wrong side index %d. Replaced with 1.\n", i, side);
        side = 1;
    }

    //e6y: check for wrong indexes
    if ((unsigned)ldef.sidenum[side] >= (unsigned)map.m_sidedefs.size()) {
        utils::abort(std::format("Seg::initializeZNodes: linedef {} for seg {} references a non-existent sidedef {}",
                                 linedef,
                                 i,
                                 (unsigned)ldef.sidenum[side]));
    }

    this->sidedef = &map.m_sidedefs[ldef.sidenum[side]];

    /* cph 2006/09/30 - our frontsector can be the second side of the
    * linedef, so must check for NO_INDEX in case we are incorrectly
    * referencing the back of a 1S line */
    if (ldef.sidenum[side] != NO_INDEX) {
        this->frontsector = map.m_sidedefs[ldef.sidenum[side]].sector;
    } else {
        this->frontsector = 0;
        // lprintf(LO_DEBUG, "P_LoadZSegs: front of seg %i has no sidedef\n", i);
    }

    if ((ldef.flags & ML_TWOSIDED) && (ldef.sidenum[side ^ 1] != NO_INDEX))
        this->backsector = map.m_sidedefs[ldef.sidenum[side ^ 1]].sector;
    else
        this->backsector = 0;

    this->v1 = &map.m_vertices[v1];
    this->v2 = &map.m_vertices[v2];

    this->offset = getOffset(this->v1, (side ? ldef.v2 : ldef.v1));
    this->angle = map.m_game->pointToAngle2(this->v1->m_x, this->v1->m_y, this->v2->m_x, this->v2->m_y);
    //this->angle = (int)((float)atan2(this->v2->y - this->v1->y,this->v2->x - this->v1->x) * (ANG180 / M_PI));
}

void Node::initializeDefault(const wad::Node& node, Map& map) {
    x = LittleShort(node.m_xPartitionStart) << FRACBITS;
    y = LittleShort(node.m_yPartitionStart) << FRACBITS;
    dx = LittleShort(node.m_xPartitionChange) << FRACBITS;
    dy = LittleShort(node.m_yPartitionChange) << FRACBITS;

    for (size_t j = 0; j < 2; j++) {
        // e6y: support for extended nodes
        children[j] = (unsigned short)LittleShort(node.m_children[j]);

        // e6y: support for extended nodes
        if (children[j] == 0xFFFF) {
            children[j] = -1;
        } else if (children[j] & 0x8000) {
            // Convert to extended type
            children[j] &= ~0x8000;

            // haleyjd 11/06/10: check for invalid subsector reference
            if (children[j] >= map.m_subsectors.size()) {
                spdlog::error("Node::initializeDefault: BSP tree references invalid subsector {}.", children[j]);
                children[j] = 0;
            }

            children[j] |= NF_SUBSECTOR;
        }

        for (size_t k = 0; k < 4; k++) {
            bbox[j][k] = LittleShort(node.m_bbox[j][k]) << FRACBITS;
        }
    }
}

void Node::initializeV4(const wad::Node& seg, Map& map) {
    x = LittleShort(seg.m_xPartitionStart) << FRACBITS;
    y = LittleShort(seg.m_yPartitionStart) << FRACBITS;
    dx = LittleShort(seg.m_xPartitionChange) << FRACBITS;
    dy = LittleShort(seg.m_yPartitionChange) << FRACBITS;

    for (size_t j = 0; j < 2; j++) {
        // MB 2020-04-22: Fix endianess for DeePBSP V4 extended nodes
        children[j] = LittleLong(seg.m_children[j]);

        for (size_t k = 0; k < 4; k++) {
            bbox[j][k] = LittleShort(seg.m_bbox[j][k]) << FRACBITS;
        }
    }
}

void Node::initializeZNodes(const wad::Node& seg, Map& map) {
    x = LittleShort(seg.m_xPartitionStart) << FRACBITS;
    y = LittleShort(seg.m_yPartitionStart) << FRACBITS;
    dx = LittleShort(seg.m_xPartitionChange) << FRACBITS;
    dy = LittleShort(seg.m_yPartitionChange) << FRACBITS;

    for (size_t j = 0; j < 2; j++) {
        children[j] = LittleLong(seg.m_children[j]);

        for (size_t k = 0; k < 4; k++) {
            bbox[j][k] = LittleShort(seg.m_bbox[j][k]) << FRACBITS;
        }
    }
}

void Node::initializeZNodes2(const wad::Node& seg, Map& map) {
    x = LittleLong(seg.m_xPartitionStart);
    y = LittleLong(seg.m_yPartitionStart);
    dx = LittleLong(seg.m_xPartitionChange);
    dy = LittleLong(seg.m_yPartitionChange);

    for (size_t j = 0; j < 2; j++) {
        children[j] = LittleLong(seg.m_children[j]);

        for (size_t k = 0; k < 4; k++) {
            bbox[j][k] = LittleShort(seg.m_bbox[j][k]) << FRACBITS;
        }
    }
}

Divline::Divline(const Linedef& line) {
    m_x = line.v1->m_x;
    m_y = line.v1->m_y;
    m_dx = line.dx;
    m_dy = line.dy;
}

void Sector::collectSecretCommon(Player* player) {
    flags &= ~SECF_SECRET;
    player->collectSecret();
}

void Sector::collectSecretVanilla(Player* player) {
    special = 0;
    collectSecretCommon(player);
}

void Sector::collectSecretBoom(Player* player) {
    special &= ~SECRET_MASK;
    if (special < 32) special = 0;
    collectSecretCommon(player);
}

SecNode* SecNode::deleteSecNode(SecNode* node) {
    SecNode* tp; // prev node on thing thread
    SecNode* tn; // next node on thing thread
    SecNode* sp; // prev node on sector thread
    SecNode* sn; // next node on sector thread

    if (node) {
        // Unlink from the Thing thread. The Thing thread begins at
        // sector_list and not from mobj_t->touching_sectorlist.

        tp = node->m_tprev;
        tn = node->m_tnext;
        if (tp) tp->m_tnext = tn;
        if (tn) tn->m_tprev = tp;

        // Unlink from the sector thread. This thread begins at
        // sector_t->touching_thinglist.

        sp = node->m_sprev;
        sn = node->m_snext;
        if (sp)
            sp->m_snext = sn;
        else
            node->m_sector->touching_thinglist = sn;
        if (sn) sn->m_sprev = sp;

        // Return this node to the freelist

        std::free(node);
        return (tn);
    }
    return nullptr;
}

void SecNode::deleteSecNodeList(SecNode* node) {
    while (node) {
        node = deleteSecNode(node);
    }
}

SecNode* SecNode::allocate() {
    SecNode* node = (SecNode*)std::malloc(sizeof(SecNode));
    std::memset(node, 0, sizeof(SecNode));
    return node;
}

}