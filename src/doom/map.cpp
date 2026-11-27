#include "map.hpp"
#include "cast.hpp"
#include "doom/angle.hpp"
#include "doom/linespecial.hpp"
#include "doom/map_format.hpp"
#include "doom/map_types.hpp"
#include "doom/math.hpp"
#include "doom/play/map.hpp"
#include "doom/game.hpp"
#include "doom/sounds.hpp"
#include "doom/unchanged/m_swap.hpp"
#include "doom/play/forces.hpp"
#include "utils.hpp"
#include "wad/wad.hpp"

namespace doom {

//
// jff 10/6/98
// New code added to speed up calculation of internal blockmap
// Algorithm is order of nlines*(ncols+nrows) not nlines*ncols*nrows
//

constexpr int blkshift = 7; /* places to shift rel position for cell num */
constexpr int blkmask = ((1 << blkshift) - 1); /* mask for rel position within cell */
constexpr int blkmargin = 0; /* size guardband around map used */
// jff 10/8/98 use guardband>0
// jff 10/12/98 0 ok with + 1 in rows,cols

// type used to list lines in each block
struct LineList {
    long num = 0;
    LineList* next = nullptr;
};

//
// Subroutine to add a line number to a block list
// It simply returns if the line is already in the block
//

static void
addBlockLine(std::vector<LineList*>& lists, std::vector<int>& count, std::vector<int>& done, int blockno, long lineno) {
    if (done[blockno]) return;

    LineList* l = new LineList;
    l->num = lineno;
    l->next = lists[blockno];
    lists[blockno] = l;
    count[blockno]++;
    done[blockno] = 1;
}

//
// Actually construct the blockmap lump from the level data
//
// This finds the intersection of each linedef with the column and
// row lines at the left and bottom of each blockmap cell. It then
// adds the line to all block lists touching the intersection.
//

static Blockmap createBlockMap(Map& map, size_t vertexLimit) {
    Blockmap ret;

    int xorg, yorg; // blockmap origin (lower left)
    int nrows, ncols; // blockmap dimensions
    std::vector<LineList*> blocklists; // array of pointers to lists of lines
    std::vector<int> blockcount; // array of counters of line lists
    std::vector<int> blockdone; // array keeping track of blocks/line
    int NBlocks; // number of cells = nrows*ncols
    long linetotal = 0; // total length of all blocklists
    int i, j;
    int map_minx = INT_MAX; // init for map limits search
    int map_miny = INT_MAX;
    int map_maxx = INT_MIN;
    int map_maxy = INT_MIN;

    // scan for map limits, which the blockmap must enclose

    // This fixes MBF's code, which has a bug where maxx/maxy
    // are wrong if the 0th node has the largest x or y
    if (vertexLimit) {
        map_minx = map_maxx = map.m_vertices[0].m_x;
        map_miny = map_maxy = map.m_vertices[0].m_y;
    }

    for (i = 0; i < vertexLimit; i++) {
        Fixed t;

        if ((t = map.m_vertices[i].m_x) < map_minx)
            map_minx = t;
        else if (t > map_maxx)
            map_maxx = t;
        if ((t = map.m_vertices[i].m_y) < map_miny)
            map_miny = t;
        else if (t > map_maxy)
            map_maxy = t;
    }
    map_minx >>= FRACBITS; // work in map coords, not fixed_t
    map_maxx >>= FRACBITS;
    map_miny >>= FRACBITS;
    map_maxy >>= FRACBITS;

    // set up blockmap area to enclose level plus margin

    xorg = map_minx - blkmargin;
    yorg = map_miny - blkmargin;
    ncols = (map_maxx + blkmargin - xorg + 1 + blkmask) >> blkshift; //jff 10/12/98
    nrows = (map_maxy + blkmargin - yorg + 1 + blkmask) >> blkshift; //+1 needed for
    NBlocks = ncols * nrows; //map exactly 1 cell

    // create the array of pointers on NBlocks to blocklists
    // also create an array of linelist counts on NBlocks
    // finally make an array in which we can mark blocks done per line

    // CPhipps - calloc's
    ret.m_blocklist.resize(NBlocks);
    ret.m_blocklinks.resize(NBlocks);
    blocklists.resize(NBlocks, nullptr);
    blockcount.resize(NBlocks, 0);
    blockdone.resize(NBlocks, 0);

    // initialize each blocklist, and enter the trailing -1 in all blocklists
    // note the linked list of lines grows backwards

    for (i = 0; i < NBlocks; i++) {
        blocklists[i] = new LineList;
        blocklists[i]->num = -1;
        blocklists[i]->next = nullptr;
        blockcount[i]++;
    }

    // For each linedef in the wad, determine all blockmap blocks it touches,
    // and add the linedef number to the blocklists for those blocks

    for (i = 0; i < map.m_linedefs.size(); i++) {
        int x1 = map.m_linedefs[i].v1->m_x >> FRACBITS; // lines[i] map coords
        int y1 = map.m_linedefs[i].v1->m_y >> FRACBITS;
        int x2 = map.m_linedefs[i].v2->m_x >> FRACBITS;
        int y2 = map.m_linedefs[i].v2->m_y >> FRACBITS;
        int dx = x2 - x1;
        int dy = y2 - y1;
        int vert = !dx; // lines[i] slopetype
        int horiz = !dy;
        int spos = (dx ^ dy) > 0;
        int sneg = (dx ^ dy) < 0;
        int bx, by; // block cell coords
        int minx = x1 > x2 ? x2 : x1; // extremal lines[i] coords
        int maxx = x1 > x2 ? x1 : x2;
        int miny = y1 > y2 ? y2 : y1;
        int maxy = y1 > y2 ? y1 : y2;

        // no blocks done for this linedef yet

        memset(blockdone.data(), 0, blockdone.size() * sizeof(int));

        // The line always belongs to the blocks containing its endpoints

        bx = (x1 - xorg) >> blkshift;
        by = (y1 - yorg) >> blkshift;
        addBlockLine(blocklists, blockcount, blockdone, by * ncols + bx, i);
        bx = (x2 - xorg) >> blkshift;
        by = (y2 - yorg) >> blkshift;
        addBlockLine(blocklists, blockcount, blockdone, by * ncols + bx, i);

        // For each column, see where the line along its left edge, which
        // it contains, intersects the Linedef i. Add i to each corresponding
        // blocklist.

        if (!vert) // don't interesect vertical lines with columns
        {
            for (j = 0; j < ncols; j++) {
                // intersection of Linedef with x=xorg+(j<<blkshift)
                // (y-y1)*dx = dy*(x-x1)
                // y = dy*(x-x1)+y1*dx;

                int x = xorg + (j << blkshift); // (x,y) is intersection
                int y = (dy * (x - x1)) / dx + y1;
                int yb = (y - yorg) >> blkshift; // block row number
                int yp = (y - yorg) & blkmask; // y position within block

                if (yb < 0 || yb > nrows - 1) // outside blockmap, continue
                    continue;

                if (x < minx || x > maxx) // line doesn't touch column
                    continue;

                // The cell that contains the intersection point is always added

                addBlockLine(blocklists, blockcount, blockdone, ncols * yb + j, i);

                // if the intersection is at a corner it depends on the slope
                // (and whether the line extends past the intersection) which
                // blocks are hit

                if (yp == 0) // intersection at a corner
                {
                    if (sneg) //   \ - blocks x,y-, x-,y
                    {
                        if (yb > 0 && miny < y)
                            addBlockLine(blocklists, blockcount, blockdone, ncols * (yb - 1) + j, i);
                        if (j > 0 && minx < x) addBlockLine(blocklists, blockcount, blockdone, ncols * yb + j - 1, i);
                    } else if (spos) //   / - block x-,y-
                    {
                        if (yb > 0 && j > 0 && minx < x)
                            addBlockLine(blocklists, blockcount, blockdone, ncols * (yb - 1) + j - 1, i);
                    } else if (horiz) //   - - block x-,y
                    {
                        if (j > 0 && minx < x) addBlockLine(blocklists, blockcount, blockdone, ncols * yb + j - 1, i);
                    }
                } else if (j > 0 && minx < x) // else not at corner: x-,y
                    addBlockLine(blocklists, blockcount, blockdone, ncols * yb + j - 1, i);
            }
        }

        // For each row, see where the line along its bottom edge, which
        // it contains, intersects the Linedef i. Add i to all the corresponding
        // blocklists.

        if (!horiz) {
            for (j = 0; j < nrows; j++) {
                // intersection of Linedef with y=yorg+(j<<blkshift)
                // (x,y) on Linedef i satisfies: (y-y1)*dx = dy*(x-x1)
                // x = dx*(y-y1)/dy+x1;

                int y = yorg + (j << blkshift); // (x,y) is intersection
                int x = (dx * (y - y1)) / dy + x1;
                int xb = (x - xorg) >> blkshift; // block column number
                int xp = (x - xorg) & blkmask; // x position within block

                if (xb < 0 || xb > ncols - 1) // outside blockmap, continue
                    continue;

                if (y < miny || y > maxy) // line doesn't touch row
                    continue;

                // The cell that contains the intersection point is always added

                addBlockLine(blocklists, blockcount, blockdone, ncols * j + xb, i);

                // if the intersection is at a corner it depends on the slope
                // (and whether the line extends past the intersection) which
                // blocks are hit

                if (xp == 0) // intersection at a corner
                {
                    if (sneg) //   \ - blocks x,y-, x-,y
                    {
                        if (j > 0 && miny < y) addBlockLine(blocklists, blockcount, blockdone, ncols * (j - 1) + xb, i);
                        if (xb > 0 && minx < x) addBlockLine(blocklists, blockcount, blockdone, ncols * j + xb - 1, i);
                    } else if (vert) //   | - block x,y-
                    {
                        if (j > 0 && miny < y) addBlockLine(blocklists, blockcount, blockdone, ncols * (j - 1) + xb, i);
                    } else if (spos) //   / - block x-,y-
                    {
                        if (xb > 0 && j > 0 && miny < y)
                            addBlockLine(blocklists, blockcount, blockdone, ncols * (j - 1) + xb - 1, i);
                    }
                } else if (j > 0 && miny < y) // else not on a corner: x,y-
                    addBlockLine(blocklists, blockcount, blockdone, ncols * (j - 1) + xb, i);
            }
        }
    }

    // Add initial 0 to all blocklists
    // count the total number of lines (and 0's and -1's)

    memset(blockdone.data(), 0, blockdone.size() * sizeof(int));
    for (i = 0, linetotal = 0; i < NBlocks; i++) {
        addBlockLine(blocklists, blockcount, blockdone, i, 0);
        linetotal += blockcount[i];
    }

    // Create the blockmap lump

    std::vector<int> blockmaplump(4 + NBlocks + linetotal);
    // blockmap header

    blockmaplump[0] = ret.m_xOrigin = xorg << FRACBITS;
    blockmaplump[1] = ret.m_yOrigin = yorg << FRACBITS;
    blockmaplump[2] = ret.m_columns = ncols;
    blockmaplump[3] = ret.m_rows = nrows;

    // offsets to lists and block lists

    for (i = 0; i < NBlocks; i++) {
        std::vector<int>& retList = ret.m_blocklist[i];
        LineList* bl = blocklists[i];
        long offs = blockmaplump[4 + i] = // set offset to block's list
            (i ? blockmaplump[4 + i - 1] : 4 + NBlocks) + (i ? blockcount[i - 1] : 0);

        // add the lines in each block's list to the blockmaplump
        // delete each list node as we go

        while (bl) {
            LineList* tmp = bl->next;
            blockmaplump[offs++] = bl->num;
            if (bl->num != -1) retList.push_back(bl->num);
            delete bl;
            bl = tmp;
        }
    }

    return ret;
}

static int getOffset(Vertex* v1, Vertex* v2) {
    float a, b;
    int r;
    a = (float)(v1->m_x - v2->m_x) / (float)FRACUNIT;
    b = (float)(v1->m_y - v2->m_y) / (float)FRACUNIT;
    r = (int)(std::sqrt(a * a + b * b) * (float)FRACUNIT);
    return r;
}

Map::Map(Game* game, const wad::Map& map)
    : m_game(game) {
    m_episode = map.getEpisode();
    m_mapNum = map.getMapNumber();

    m_vertices.reserve(map.getVertices().size());
    for (size_t i = 0; i < map.getVertices().size(); i++) {
        auto& wadVtx = map.getVertices()[i];
        m_vertices.emplace_back(wadVtx).m_index = i;
    }

    m_sectors.reserve(map.getSectors().size());
    for (uint32_t i = 0; i < map.getSectors().size(); i++) {
        m_sectors.emplace_back(map.getSectors()[i]).m_sectorIndex = i;
    }

    for (Sector& sector : m_sectors) {
        m_sectorsForTag[sector.tag].push_back(&sector);
    }

    m_sidedefs.resize(map.getSidedefs().size());

    m_linedefs.reserve(map.getLinedefs().size());
    for (uint32_t i = 0; i < map.getLinedefs().size(); i++) {
        Linedef& line = m_linedefs.emplace_back(map.getLinedefs()[i], *this);
        line.m_linedefIndex = i;
        m_linesForTag[line.id].push_back(&line);
    }

    for (uint32_t i = 0; i < map.getSidedefs().size(); i++) {
        int pSpecial = m_sidedefs[i].special;
        (m_sidedefs[i] = Sidedef(map.getSidedefs()[i], *this)).m_index = i;
        m_sidedefs[i].special = pSpecial;
        m_game->m_mapFormat->postProcessSidedefSpecial(&m_sidedefs[i], map.getSidedefs()[i].m_middleTextureName);
    }

    for (auto& line : m_linedefs) {
        line.frontsector = m_sidedefs[line.sidenum[0]].sector;
        line.backsector = line.sidenum[1] != NO_INDEX ? m_sidedefs[line.sidenum[1]].sector : 0;
        m_game->m_mapFormat->postProcessLineSpecial(&line, *this);
    }

    if (!map.getBlockmap().m_blocklist.empty() && map.getBlockmap().m_rows != -1 && map.getBlockmap().m_columns != -1) {
        m_blockmap = Blockmap(map.getBlockmap());
    } else {
        m_blockmap = createBlockMap(*this, map.getOriginalVerticesSize());
    }

    m_subsectors.reserve(map.getSubsectors().size());
    m_nodes.reserve(map.getNodes().size());
    m_segs.reserve(map.getSegs().size());
    int glnodes = -1;
    switch (map.getNodeVersion()) {
    case wad::NodeVersion::DefaultBspNodes: {
        for (size_t i = 0; i < map.getSegs().size(); i++)
            m_segs.emplace_back().initializeDefault(map.getSegs()[i], *this, i);
        for (auto& wadSubsector : map.getSubsectors())
            m_subsectors.emplace_back().initializeDefault(wadSubsector, *this);
        for (auto& wadNode : map.getNodes()) m_nodes.emplace_back().initializeDefault(wadNode, *this);
        break;
    }
    case wad::NodeVersion::DeepBspV4Nodes: {
        for (size_t i = 0; i < map.getSegs().size(); i++)
            m_segs.emplace_back().initializeV4(map.getSegs()[i], *this, i);
        for (auto& wadSubsector : map.getSubsectors()) m_subsectors.emplace_back().initializeV4(wadSubsector, *this);
        for (auto& wadNode : map.getNodes()) m_nodes.emplace_back().initializeV4(wadNode, *this);
        break;
    }
    case wad::NodeVersion::ZDoomXNODNodes:
    case wad::NodeVersion::ZDoomZNODNodes: {
        for (size_t i = 0; i < map.getSegs().size(); i++)
            m_segs.emplace_back().initializeZNodes(map.getSegs()[i], *this, i);
        for (auto& wadSubsector : map.getSubsectors())
            m_subsectors.emplace_back().initializeZNodes(wadSubsector, *this);
        for (auto& wadNode : map.getNodes()) m_nodes.emplace_back().initializeZNodes(wadNode, *this);
        break;
    }
    case wad::NodeVersion::ZDoomXGLNNodes:
    case wad::NodeVersion::ZDoomZGLNNodes: {
        for (auto& wadSubsector : map.getSubsectors())
            m_subsectors.emplace_back().initializeZNodes(wadSubsector, *this);
        for (auto& wadNode : map.getNodes()) m_nodes.emplace_back().initializeZNodes(wadNode, *this);
        glnodes = 1;
        break;
    }
    case wad::NodeVersion::ZDoomXGL2Nodes:
    case wad::NodeVersion::ZDoomZGL2Nodes: {
        for (auto& wadSubsector : map.getSubsectors())
            m_subsectors.emplace_back().initializeZNodes(wadSubsector, *this);
        for (auto& wadNode : map.getNodes()) m_nodes.emplace_back().initializeZNodes(wadNode, *this);
        glnodes = 2;
        break;
    }
    case wad::NodeVersion::ZDoomXGL3Nodes:
    case wad::NodeVersion::ZDoomZGL3Nodes: {
        for (auto& wadSubsector : map.getSubsectors())
            m_subsectors.emplace_back().initializeZNodes(wadSubsector, *this);
        for (auto& wadNode : map.getNodes()) m_nodes.emplace_back().initializeZNodes2(wadNode, *this);
        glnodes = 3;
        break;
    }
    case wad::NodeVersion::Unknown:
    case wad::NodeVersion::Count:
        break;
    }

    if (glnodes != -1) {
        loadGLZSegs(game, map, glnodes);
    }

    m_reject = map.getReject();
    rejectOverrun(m_reject.size(), groupLines());
    initSubsectorLines();

    m_things.reserve(map.getThings().size());
    for (auto& wadThing : map.getThings()) m_things.emplace_back(wadThing);

    m_game->m_skipBlStart = true;
    for (auto& list : m_blockmap.m_blocklist) {
        if (list.empty() || list[0] == 0) continue;
        m_game->m_skipBlStart = false;
        break;
    }
}

void Map::spawnSpecials() {
    for (size_t i = 0; i < m_sectors.size(); i++) {
        m_game->m_mapFormat->initSectorSpecial(&m_sectors[i], i);
    }

    for (size_t i = 0; i < m_linedefs.size(); i++) {
        m_game->m_mapFormat->spawnScroller(&m_linedefs[i], i);
    }

    if (m_game->hasDemoCompatibility()) return spawnVanillaExtras();

    for (size_t i = 0; i < m_linedefs.size(); i++) {
        m_game->m_mapFormat->spawnPusher(&m_linedefs[i]);
    }

    for (size_t i = 0; i < m_linedefs.size(); i++) {
        m_game->m_mapFormat->spawnFriction(&m_linedefs[i]);
    }

    for (size_t i = 0; i < m_linedefs.size(); i++) {
        m_game->m_mapFormat->spawnExtra(&m_linedefs[i], i);
    }
}

void Map::loadGLZSegs(Game* game, const wad::Map& map, int type) {
    m_segs.resize(map.getSegs().size());
    for (size_t i = 0; i < m_subsectors.size(); ++i) {
        for (size_t j = 0; j < m_subsectors[i].numlines; ++j) {
            unsigned int v1;
            // unsigned int partner;
            unsigned int line;
            unsigned char side;
            Seg* seg;
            const wad::Seg& ml = map.getSegs()[map.getSubsectors()[i].m_firstSeg + j];

            if (type < 2) {
                v1 = LittleLong(ml.m_startVertex);
                // partner = LittleLong(ml.v2);
                line = (unsigned short)LittleShort(ml.m_linedef);
                side = ml.m_direction;

                if (line == 0xffff) line = 0xffffffff;
            } else {
                v1 = LittleLong(ml.m_startVertex);
                // partner = LittleLong(ml2->v2);
                line = (unsigned int)LittleLong(ml.m_linedef);
                side = ml.m_direction;
            }

            seg = &m_segs[m_subsectors[i].firstline + j];

            seg->v1 = &m_vertices[v1];
            if (j == 0) {
                seg[m_subsectors[i].numlines - 1].v2 = seg->v1;
            } else {
                seg[-1].v2 = seg->v1;
            }

            if (line != 0xffffffff) {
                Linedef* ldef;

                if ((unsigned int)line >= (unsigned int)m_linedefs.size()) {
                    utils::abort(
                        std::format("Map::loadGLZSegs: seg {}, {} references a non-existent linedef {}", i, j, line));
                }

                ldef = &m_linedefs[line];
                seg->linedef = ldef;

                if (side != 0 && side != 1) {
                    utils::abort(
                        std::format("Map::loadGLZSegs: seg {}, {} references a non-existent side {}", i, j, side));
                }

                if ((unsigned)ldef->sidenum[side] >= (unsigned)m_sidedefs.size()) {
                    utils::abort(
                        std::format("Map::loadGLZSegs: linedef {} for seg {}, {} references a non-existent sidedef {}",
                                    line,
                                    i,
                                    j,
                                    ldef->sidenum[side]));
                }

                seg->sidedef = &m_sidedefs[ldef->sidenum[side]];

                /* cph 2006/09/30 - our frontsector can be the second side of the
                * linedef, so must check for NO_INDEX in case we are incorrectly
                * referencing the back of a 1S line */
                if (ldef->sidenum[side] != NO_INDEX) {
                    seg->frontsector = m_sidedefs[ldef->sidenum[side]].sector;
                } else {
                    seg->frontsector = 0;
                    // lprintf(LO_DEBUG, "P_LoadGLZSegs: front of seg %d, %d has no sidedef\n", i, j);
                }

                if ((ldef->flags & ML_TWOSIDED) && (ldef->sidenum[side ^ 1] != NO_INDEX))
                    seg->backsector = m_sidedefs[ldef->sidenum[side ^ 1]].sector;
                else
                    seg->backsector = 0;

                seg->offset = getOffset(seg->v1, (side ? ldef->v2 : ldef->v1));
            } else {
                seg->angle = 0;
                seg->offset = 0;
                seg->linedef = nullptr;
                seg->sidedef = nullptr;
                seg->frontsector = m_segs[m_subsectors[i].firstline].frontsector;
                seg->backsector = seg->frontsector;
            }
        }

        // Need all vertices to be defined before setting angles
        for (size_t j = 0; j < m_subsectors[i].numlines; ++j) {
            Seg* seg = &m_segs[m_subsectors[i].firstline + j];

            if (seg->linedef) {
                seg->angle = game->pointToAngle2(seg->v1->m_x, seg->v1->m_y, seg->v2->m_x, seg->v2->m_y);
            }
        }
    }
}

int Map::groupLines() {
    for (auto& sub : m_subsectors) {
        Seg* seg = &m_segs[sub.firstline];
        sub.sector = nullptr;
        for (size_t j = 0; j < sub.numlines; j++) {
            if (seg->sidedef) {
                sub.sector = seg->sidedef->sector;
                break;
            }
            seg++;
        }
        if (!sub.sector) {
            utils::abort("Subsector a part of no sector!");
        }
    }

    int total = m_linedefs.size();

    for (auto& sector : m_sectors) {
        sector.blockbox.clear();
    }

    for (auto& line : m_linedefs) {
        line.frontsector->addLine(&line);
        if (line.backsector && line.backsector != line.frontsector) {
            line.backsector->addLine(&line);
            total++;
        }
    }

    for (auto& sector : m_sectors) {
        BoundingBox& bbox = sector.blockbox; // cph - For convenience, so
        // I can sue the old code unchanged
        sector.bbox.m_box[0] = sector.blockbox.m_box[0] >> FRACTOMAPBITS;
        sector.bbox.m_box[1] = sector.blockbox.m_box[1] >> FRACTOMAPBITS;
        sector.bbox.m_box[2] = sector.blockbox.m_box[2] >> FRACTOMAPBITS;
        sector.bbox.m_box[3] = sector.blockbox.m_box[3] >> FRACTOMAPBITS;

        // set the degenmobj_t to the middle of the bounding box
        if (m_game->m_comp[comp_sound]) {
            sector.soundorg.m_x = (bbox[BOXRIGHT] + bbox[BOXLEFT]) / 2;
            sector.soundorg.m_y = (bbox[BOXTOP] + bbox[BOXBOTTOM]) / 2;
        } else {
            //e6y: fix sound origin for large levels
            sector.soundorg.m_x = bbox[BOXRIGHT] / 2 + bbox[BOXLEFT] / 2;
            sector.soundorg.m_y = bbox[BOXTOP] / 2 + bbox[BOXBOTTOM] / 2;
        }

        // adjust bounding box to map blocks
        int block = Map::getSafeBlockY(bbox.m_box[BOXTOP] - m_blockmap.m_yOrigin + MAXRADIUS);
        block = block >= m_blockmap.m_rows ? m_blockmap.m_rows - 1 : block;
        sector.blockbox.m_box[BOXTOP] = block;

        block = Map::getSafeBlockY(bbox.m_box[BOXBOTTOM] - m_blockmap.m_yOrigin - MAXRADIUS);
        block = block < 0 ? 0 : block;
        sector.blockbox.m_box[BOXBOTTOM] = block;

        block = Map::getSafeBlockX(bbox.m_box[BOXRIGHT] - m_blockmap.m_xOrigin + MAXRADIUS);
        block = block >= m_blockmap.m_columns ? m_blockmap.m_columns - 1 : block;
        sector.blockbox.m_box[BOXRIGHT] = block;

        block = Map::getSafeBlockX(bbox.m_box[BOXLEFT] - m_blockmap.m_xOrigin - MAXRADIUS);
        block = block < 0 ? 0 : block;
        sector.blockbox.m_box[BOXLEFT] = block;
    }

    return total;
}

int Map::getSafeBlockX(int coord) {
    coord >>= MAPBLOCKSHIFT;

    // If x is LE than those special values, interpret as positive.
    // Otherwise, leave it as it is.
    if (m_game->comperr(comperr_blockmap) && coord <= m_blockmap.m_xNeg) return coord & 0x1FF; // Broke width boundary

    return coord;
}

int Map::getSafeBlockY(int coord) {
    coord >>= MAPBLOCKSHIFT;

    // If y is LE than those special values, interpret as positive.
    // Otherwise, leave it as it is.
    if (m_game->comperr(comperr_blockmap) && coord <= m_blockmap.m_yNeg) return coord & 0x1FF; // Broke width boundary

    return coord;
}

bool Map::ITGetSectors(Linedef& ld) {
    if (m_tmBbox[BOXRIGHT] <= ld.m_bbox[BOXLEFT] || m_tmBbox[BOXLEFT] >= ld.m_bbox[BOXRIGHT] ||
        m_tmBbox[BOXTOP] <= ld.m_bbox[BOXBOTTOM] || m_tmBbox[BOXBOTTOM] >= ld.m_bbox[BOXTOP])
        return true;

    if (m_game->m_mapFormat->boxOnLineSide(m_tmBbox, ld) != -1) return true;

    // This line crosses through the object.

    // Collect the sector(s) from the line and add to the
    // sector_list you're examining. If the Thing ends up being
    // allowed to move to this position, then the sector_list
    // will be attached to the Thing's mobj_t at touching_sectorlist.

    m_sectorList = addSecnode(ld.frontsector, m_tmThing, m_sectorList);

    /* Don't assume all lines are 2-sided, since some Things
   * like MT_TFOG are allowed regardless of whether their radius takes
   * them beyond an impassable linedef.
   *
   * killough 3/27/98, 4/4/98:
   * Use sidedefs instead of 2s flag to determine two-sidedness.
   * killough 8/1/98: avoid duplicate if same sector on both sides
   * cph - DEMOSYNC? */

    if (ld.backsector && ld.backsector != ld.frontsector)
        m_sectorList = addSecnode(ld.backsector, m_tmThing, m_sectorList);

    return true;
}

bool Map::ITCheckThing(Mobj* thing) {
    // killough 11/98: add touchy things
    if (!(thing->flags & (MF_SOLID | MF_SPECIAL | MF_SHOOTABLE | MF_TOUCHY))) return true;

    int damage;
    Fixed blockdist = thing->radius + m_tmThing->radius;

    if (std::abs(thing->x - m_tmX) >= blockdist || std::abs(thing->y - m_tmY) >= blockdist)
        return true; // didn't hit it

    // killough 11/98:
    //
    // This test has less information content (it's almost always false), so it
    // should not be moved up to first, as it adds more overhead than it removes.

    // don't clip against self

    if (thing == m_tmThing) return true;

    if (m_game->m_mapFormat->hexen) m_blockingMobj = thing;

    /* killough 11/98:
    *
    * TOUCHY flag, for mines or other objects which die on contact with solids.
    * If a solid object of a different type comes in contact with a touchy
    * thing, and the touchy thing is not the sole one moving relative to fixed
    * surroundings such as walls, then the touchy thing dies immediately.
    */

    if (thing->flags & MF_TOUCHY && // touchy object
        m_tmThing->flags & MF_SOLID && // solid object touches it
        thing->health > 0 && // touchy object is alive
        (thing->intflags & MIF_ARMED || // Thing is an armed mine
         thing->isSentient()) && // ... or a sentient thing
        (thing->type != m_tmThing->type || // only different species
         thing->type == m_game->m_mtPlayer) && // ... or different players
        thing->z + thing->height >= m_tmThing->z && // touches vertically
        m_tmThing->z + m_tmThing->height >= thing->z &&
        (thing->type ^ MT_PAIN) | // PEs and lost souls
            (m_tmThing->type ^ MT_SKULL) && // are considered same
        (thing->type ^ MT_SKULL) | // (but Barons & Knights
            (m_tmThing->type ^ MT_PAIN)) // are intentionally not)
    {
        thing->dealDamage(NULL, NULL, thing->health); // kill object
        return true;
    }

    if (m_tmThing->flags2 & MF2_PASSMOBJ) { // check if a mobj passed over/under another object
        if (m_game->isRaven()) {
            if ((m_tmThing->type == HERETIC_MT_IMP || m_tmThing->type == HERETIC_MT_WIZARD) &&
                (thing->type == HERETIC_MT_IMP ||
                 thing->type == HERETIC_MT_WIZARD)) { // don't let imps/wizards fly over other imps/wizards
                return false;
            }

            if (m_tmThing->type == HEXEN_MT_BISHOP &&
                thing->type == HEXEN_MT_BISHOP) { // don't let bishops fly over other bishops
                return false;
            }
        }

        if ((m_game->m_mapFormat->hexen ? m_tmThing->z >= thing->z + thing->height
                                        : m_tmThing->z > thing->z + thing->height) &&
            !(thing->flags & MF_SPECIAL)) {
            return (true);
        } else if ((m_game->m_mapFormat->zdoom ? m_tmThing->z + m_tmThing->height <= thing->z
                                               : m_tmThing->z + m_tmThing->height < thing->z) &&
                   !(thing->flags & MF_SPECIAL)) { // under thing
            return (true);
        }
    }

    Player* thingPlayer = thing->player;

    // check for skulls slamming into things

    if (m_tmThing->flags & MF_SKULLFLY) {
        // A flying skull is smacking something.
        // Determine damage amount, and the skull comes to a dead stop.

        int new_state;
        int damage;

        if (m_game->isHexen()) {
            if (m_tmThing->type == HEXEN_MT_MINOTAUR) {
                // Slamming minotaurs shouldn't move non-creatures
                if (!(thing->flags & MF_COUNTKILL)) {
                    return (false);
                }
            } else if (m_tmThing->type == HEXEN_MT_HOLY_FX) {
                if (thing->flags & MF_SHOOTABLE && thing != m_tmThing->target.get()) {
                    if (m_game->m_netGame && !m_game->m_deathmatch && thingPlayer) { // don't attack other co-op players
                        return true;
                    }
                    if (thing->flags2 & MF2_REFLECTIVE && (thingPlayer || thing->flags2 & MF2_BOSS)) {
                        m_tmThing->special1.m = m_tmThing->target;
                        m_tmThing->target = Mobj::ref(thing);
                        return true;
                    }
                    if (thing->flags & MF_COUNTKILL || thingPlayer) {
                        m_tmThing->special1.m = Mobj::ref(thing);
                    }
                    if (m_game->m_rng.random(pr_hexen) < 96) {
                        damage = 12;
                        if (thingPlayer || thing->flags2 & MF2_BOSS) {
                            damage = 3;
                            // ghost burns out faster when attacking players/bosses
                            m_tmThing->health -= 6;
                        }
                        thing->dealDamage(m_tmThing, m_tmThing->target.get(), damage);
                        if (m_game->m_rng.random(pr_hexen) < 128) {
                            m_game->m_playManager.spawnMobj(
                                m_tmThing->x, m_tmThing->y, m_tmThing->z, HEXEN_MT_HOLY_PUFF);
                            // S_StartMobjSound(m_tmthing, hexen_sfx_spirit_attack);
                            // if (thing->flags & MF_COUNTKILL && m_game->m_rng.random(pr_hexen) < 128
                            //     && !S_GetSoundPlayingInfo(thing, hexen_sfx_puppybeat))
                            // {
                            //     if ((thing->type == HEXEN_MT_CENTAUR) ||
                            //         (thing->type == HEXEN_MT_CENTAURLEADER) ||
                            //         (thing->type == HEXEN_MT_ETTIN))
                            //     {
                            //     S_StartMobjSound(thing, hexen_sfx_puppybeat);
                            //     }
                            // }
                        }
                    }
                    if (thing->health <= 0) {
                        m_tmThing->special1.i = 0;
                        m_tmThing->special1.m = nullptr;
                    }
                }
                return true;
            }
        }

        damage = ((m_game->m_rng.random(pr_skullfly) % 8) + 1) * m_tmThing->info->m_damage;

        thing->dealDamage(m_tmThing, m_tmThing, damage);

        m_tmThing->flags &= ~MF_SKULLFLY;
        m_tmThing->momx = m_tmThing->momy = m_tmThing->momz = 0;

        if (m_game->isRaven())
            new_state = m_tmThing->info->m_seestate;
        else
            new_state = m_tmThing->info->m_spawnstate;

        m_tmThing->setState((Statenum)new_state);

        return false; // stop moving
    }

    // Check for blasted thing running into another
    if (m_tmThing->flags2 & MF2_BLASTED && thing->flags & MF_SHOOTABLE) {
        if (!(thing->flags2 & MF2_BOSS) && (thing->flags & MF_COUNTKILL)) {
            thing->momx += m_tmThing->momx;
            thing->momy += m_tmThing->momy;
            if ((thing->momx + thing->momy) > 3 * FRACUNIT) {
                damage = (m_tmThing->info->m_mass / 100) + 1;
                thing->dealDamage(m_tmThing, m_tmThing, damage);
                damage = (thing->info->m_mass / 100) + 1;
                m_tmThing->dealDamage(thing, thing, damage >> 2);
            }
            return (false);
        }
    }

    // missiles can hit other things
    // killough 8/10/98: bouncing non-solid things can hit other things too

    if (m_tmThing->flags & MF_MISSILE || (m_tmThing->flags & MF_BOUNCES && !(m_tmThing->flags & MF_SOLID))) {
        // Check for a non-shootable mobj
        if (thing->flags2 & MF2_NONSHOOTABLE) {
            return true;
        }

        // Check for passing through a ghost
        if ((thing->flags & MF_SHADOW) && (m_tmThing->flags2 & MF2_THRUGHOST)) {
            return (true);
        }

        // see if it went over / under

        if (m_tmThing->z > thing->z + thing->height) return true; // overhead

        if (m_tmThing->z + m_tmThing->height < thing->z) return true; // underneath

        if (m_game->isHexen()) {
            if (m_tmThing->flags2 & MF2_FLOORBOUNCE) {
                if (m_tmThing->target.get() == thing || !(thing->flags & MF_SOLID)) {
                    return true;
                } else {
                    return false;
                }
            }

            if (m_tmThing->type == HEXEN_MT_LIGHTNING_FLOOR || m_tmThing->type == HEXEN_MT_LIGHTNING_CEILING) {
                if (thing->flags & MF_SHOOTABLE && thing != m_tmThing->target.get()) {
                    if (thing->info->m_mass != INT_MAX) {
                        thing->momx += m_tmThing->momx >> 4;
                        thing->momy += m_tmThing->momy >> 4;
                    }
                    if ((!thingPlayer && !(thing->flags2 & MF2_BOSS)) || !(m_game->m_playManager.m_levelTime & 1)) {
                        if (thing->type == HEXEN_MT_CENTAUR ||
                            thing->type == HEXEN_MT_CENTAURLEADER) { // Lightning does more damage to centaurs
                            thing->dealDamage(m_tmThing, m_tmThing->target.get(), 9);
                        } else {
                            thing->dealDamage(m_tmThing, m_tmThing->target.get(), 3);
                        }
                        // if (!(S_GetSoundPlayingInfo(m_tmthing,
                        //                             hexen_sfx_mage_lightning_zap)))
                        // {
                        // S_StartMobjSound(m_tmthing, hexen_sfx_mage_lightning_zap);
                        // }
                        // if (thing->flags & MF_COUNTKILL && m_game->m_rng.random(pr_hexen) < 64
                        //     && !S_GetSoundPlayingInfo(thing, hexen_sfx_puppybeat))
                        // {
                        // if ((thing->type == HEXEN_MT_CENTAUR) ||
                        //     (thing->type == HEXEN_MT_CENTAURLEADER) ||
                        //     (thing->type == HEXEN_MT_ETTIN))
                        // {
                        //     S_StartMobjSound(thing, hexen_sfx_puppybeat);
                        // }
                        // }
                    }
                    m_tmThing->health--;
                    if (m_tmThing->health <= 0 || thing->health <= 0) {
                        return false;
                    }
                    if (m_tmThing->type == HEXEN_MT_LIGHTNING_FLOOR) {
                        if (m_tmThing->special2.m && !m_tmThing->special2.m->special1.m) {
                            m_tmThing->special2.m->special1.m = Mobj::ref(thing);
                        }
                    } else if (!m_tmThing->special1.m) {
                        m_tmThing->special1.m = Mobj::ref(thing);
                    }
                }
                return true; // lightning zaps through all sprites
            } else if (m_tmThing->type == HEXEN_MT_LIGHTNING_ZAP) {
                if (thing->flags & MF_SHOOTABLE && thing != m_tmThing->target.get()) {
                    auto lmo = m_tmThing->special2.m;
                    if (lmo) {
                        if (lmo->type == HEXEN_MT_LIGHTNING_FLOOR) {
                            if (lmo->special2.m && !lmo->special2.m->special1.m) {
                                lmo->special2.m->special1.m = Mobj::ref(thing);
                            }
                        } else if (!lmo->special1.m) {
                            lmo->special1.m = Mobj::ref(thing);
                        }
                        if (!(m_game->m_playManager.m_levelTime & 3)) {
                            lmo->health--;
                        }
                    }
                }
            } else if (m_tmThing->type == HEXEN_MT_MSTAFF_FX2 && thing != m_tmThing->target.get()) {
                if (!thingPlayer && !(thing->flags2 & MF2_BOSS)) {
                    switch (thing->type) {
                    case HEXEN_MT_FIGHTER_BOSS: // these not flagged boss
                    case HEXEN_MT_CLERIC_BOSS: // so they can be blasted
                    case HEXEN_MT_MAGE_BOSS:
                        break;
                    default:
                        thing->dealDamage(m_tmThing, m_tmThing->target.get(), 10);
                        return true;
                        break;
                    }
                }
            }
        }

        if (m_tmThing->target && thing->isProjectileImmune(m_tmThing->target.get())) {
            if (thing == m_tmThing->target.get())
                return true; // Don't hit self.
            else
                // e6y: Dehacked support - monsters infight
                if (thing->type != m_game->m_mtPlayer && !m_game->m_monstersInfight) // Explode, but do no damage.
                    return false; // Let players missile other players.
        }

        // killough 8/10/98: if moving thing is not a missile, no damage
        // is inflicted, and momentum is reduced if object hit is solid.

        if (!(m_tmThing->flags & MF_MISSILE)) {
            if (!(thing->flags & MF_SOLID)) {
                return true;
            } else {
                m_tmThing->momx = -m_tmThing->momx;
                m_tmThing->momy = -m_tmThing->momy;
                if (!(m_tmThing->flags & MF_NOGRAVITY)) {
                    m_tmThing->momx.m_value >>= 2;
                    m_tmThing->momy.m_value >>= 2;
                }
                return false;
            }
        }

        if (!(thing->flags & MF_SHOOTABLE)) {
            return !(thing->flags & MF_SOLID); // didn't do any damage
        }

        if (m_tmThing->flags2 & MF2_RIP) {
            if (m_game->isRaven()) {
                // if (!(thing->flags & MF_NOBLOOD) &&
                //     !(thing->flags2 & MF2_REFLECTIVE) &&
                //     !(thing->flags2 & MF2_INVULNERABLE))
                // {                   // Ok to spawn some blood
                // P_RipperBlood(m_tmthing, thing);
                // }
                // if (m_game->isHeretic()) S_StartMobjSound(m_tmthing, heretic_sfx_ripslop);
                damage = ((m_game->m_rng.random(pr_heretic) & 3) + 2) * m_tmThing->damage;
            } else {
                damage = ((m_game->m_rng.random(pr_mbf21) & 3) + 2) * m_tmThing->info->m_damage;
                if (!(thing->flags & MF_NOBLOOD))
                    m_game->m_playManager.spawnBlood(m_tmThing->x, m_tmThing->y, m_tmThing->z, damage, thing);
                if (m_tmThing->info->m_ripsound) m_tmThing->startSound(m_tmThing->info->m_ripsound);
            }

            thing->dealDamage(m_tmThing, m_tmThing->target.get(), damage);
            if (thing->flags2 & MF2_PUSHABLE && !(m_tmThing->flags2 & MF2_CANNOTPUSH)) { // Push thing
                thing->momx += m_tmThing->momx >> 2;
                thing->momy += m_tmThing->momy >> 2;
            }
            m_specHits.clear();
            return (true);
        }

        // damage / explode

        damage = m_game->isRaven() ? m_tmThing->damage : m_tmThing->info->m_damage;
        damage = ((m_game->m_rng.random(pr_damage) % 8) + 1) * damage;
        if (m_game->isRaven() && damage && !(thing->flags & MF_NOBLOOD) && !(thing->flags2 & MF2_REFLECTIVE) &&
            !(thing->flags2 & MF2_INVULNERABLE) && !(m_tmThing->type == HEXEN_MT_TELOTHER_FX1) &&
            !(m_tmThing->type == HEXEN_MT_TELOTHER_FX2) && !(m_tmThing->type == HEXEN_MT_TELOTHER_FX3) &&
            !(m_tmThing->type == HEXEN_MT_TELOTHER_FX4) && !(m_tmThing->type == HEXEN_MT_TELOTHER_FX5) &&
            m_game->m_rng.random(pr_heretic) < 192) {
            m_game->m_playManager.bloodSplatter(m_tmThing->x, m_tmThing->y, m_tmThing->z, thing);
        }
        if (!m_game->isRaven() || damage) {
            thing->dealDamage(m_tmThing, m_tmThing->target.get(), damage);
        }

        // don't traverse any more
        return false;
    }

    if (thing->flags2 & MF2_PUSHABLE && !(m_tmThing->flags2 & MF2_CANNOTPUSH)) { // Push thing
        thing->momx += m_tmThing->momx >> 2;
        thing->momy += m_tmThing->momy >> 2;
    }

    // check for special pickup

    if (thing->flags & MF_SPECIAL) {
        uint64_t solid = thing->flags & MF_SOLID;
        if (m_tmThing->flags & MF_PICKUP) { // hexen_note: can probably use tmflags here?
            auto tmplayer = m_tmThing->player;
            assert(tmplayer);
            tmplayer->touchSpecialThing(thing, m_tmThing); // can remove thing
        }
        return !solid;
    }

    // RjY
    // comperr_hangsolid, an attempt to handle blocking hanging bodies
    // A solid hanging body will allow sufficiently small things underneath it.
    if (m_game->comperr(comperr_hangsolid) &&
        !((~thing->flags) & (MF_SOLID | MF_SPAWNCEILING)) // solid and hanging
        // invert everything, then both bits should be clear
        && m_tmThing->z + m_tmThing->height <= thing->z) // head height <= base
    // top of thing trying to move under the body <= bottom of body
    {
        m_tmCeilingZ = thing->z; // pretend ceiling height is at body's base
        return true;
    }

    // killough 3/16/98: Allow non-solid moving objects to move through solid
    // ones, by allowing the moving thing (m_tmthing) to move if it's non-solid,
    // despite another solid thing being in the way.
    // killough 4/11/98: Treat no-clipping things as not blocking
    // ...but not in demo_compatibility mode

    // e6y
    // Correction of wrong return value with demo_compatibility.
    // There is no more synch on http://www.doomworld.com/sda/dwdemo/w303-115.zip
    // (with correction in setMobjInfoValue)
    if (m_game->hasDemoCompatibility() && !m_game->m_prboomComp[PC_TREAT_NO_CLIPPING_THINGS_AS_NOT_BLOCKING].state)
        return !(thing->flags & MF_SOLID);
    else
        return !((thing->flags & MF_SOLID && !(thing->flags & MF_NOCLIP)) &&
                 (m_tmThing->flags & MF_SOLID || m_game->hasDemoCompatibility()));

    // return !(thing->flags & MF_SOLID);   // old code -- killough
}

bool Map::ITCheckLine(Linedef& ld) {
    bool rail = false;

    if (m_tmBbox.m_box[BOXRIGHT] <= ld.m_bbox.m_box[BOXLEFT] || m_tmBbox.m_box[BOXLEFT] >= ld.m_bbox.m_box[BOXRIGHT] ||
        m_tmBbox.m_box[BOXTOP] <= ld.m_bbox.m_box[BOXBOTTOM] || m_tmBbox.m_box[BOXBOTTOM] >= ld.m_bbox.m_box[BOXTOP])
        return true; // didn't hit it

    if (m_game->m_mapFormat->boxOnLineSide(m_tmBbox, ld) != -1) return true; // didn't hit it

    // A line has been hit

    // The moving thing's destination position will cross the given line.
    // If this should not be allowed, return false.
    // If the line is special, keep track of it
    // to process later if the move is proven ok.
    // NOTE: specials are NOT sorted by order,
    // so two special lines that are only 8 pixels apart
    // could be crossed in either order.

    // killough 7/24/98: allow player to move out of 1s wall, to prevent sticking
    if (!ld.backsector) // one sided line
    {
        if (m_game->isHeretic()) {
            if (m_tmThing->flags & MF_MISSILE) { // Missiles can trigger impact specials
                if (ld.special) {
                    m_specHits.push_back(&ld);
                }
            }
        } else if (m_game->m_mapFormat->hexen) {
            if (m_tmThing->flags2 & MF2_BLASTED) {
                m_tmThing->dealDamage(nullptr, nullptr, m_tmThing->info->m_mass >> 5);
            }
            // TODO check for special
            // CheckForPushSpecial(ld, 0, m_tmthing);
            // CheckForDamageSpecial(ld, m_tmthing);
        }
        m_blockLine = &ld;
        return m_tmUnstuck && !untouched(ld) &&
            Fixed::mul(m_tmX - m_tmThing->x, ld.dy) > Fixed::mul(m_tmY - m_tmThing->y, ld.dx);
    }

    // killough 8/10/98: allow bouncing objects to pass through as missiles
    if (!(m_tmThing->flags & (MF_MISSILE | MF_BOUNCES)) || ld.flags & (ML_BLOCKPROJECTILES | ML_BLOCKEVERYTHING)) {
        if (ld.flags & ML_JUMPOVER) {
            rail = true;
        } else {
            // explicitly blocking everything
            // or blocking player
            // or blocking projectile
            if (ld.flags & ML_BLOCKING || (m_game->isMBF21() && m_tmThing->player && ld.flags & ML_BLOCKPLAYERS) ||
                m_tmThing->flags & (MF_MISSILE | MF_BOUNCES)) {
                if (m_game->m_mapFormat->hexen) {
                    if (m_tmThing->flags2 & MF2_BLASTED) {
                        m_tmThing->dealDamage(nullptr, nullptr, m_tmThing->info->m_mass >> 5);
                    }
                    // TODO check for special
                    // CheckForPushSpecial(ld, 0, m_tmthing);
                    // CheckForDamageSpecial(ld, m_tmthing);
                }
                return m_tmUnstuck && !untouched(ld); // killough 8/1/98: allow escape
            }

            // killough 8/9/98: monster-blockers don't affect friends
            if (!(m_tmThing->flags & MF_FRIEND || m_tmThing->player) &&
                (ld.flags & ML_BLOCKMONSTERS ||
                 (m_game->isMBF21() && ld.flags & ML_BLOCKLANDMONSTERS && !(m_tmThing->flags & MF_FLOAT)) ||
                 (ld.flags & ML_BLOCKFLOATERS && m_tmThing->flags & MF_FLOAT)) &&
                (!m_game->isHeretic() || m_tmThing->type != HERETIC_MT_POD)) {
                if (m_tmThing->flags2 & MF2_BLASTED) {
                    m_tmThing->dealDamage(nullptr, nullptr, m_tmThing->info->m_mass >> 5);
                }
                return false; // block monsters only
            }
        }
    }

    // defines a 'window' from one sector to another across this line

    lineOpening(ld, m_tmThing);

    if (rail && m_lineOpening.m_bottom == m_tmFloorZ) {
        m_lineOpening.m_bottom += (32 << FRACBITS);
    }

    // adjust floor & ceiling heights

    if (m_lineOpening.m_top < m_tmCeilingZ) {
        m_tmCeilingZ = m_lineOpening.m_top;
        m_ceilingLine = &ld;
        m_blockLine = &ld;
    }

    if (m_lineOpening.m_bottom > m_tmFloorZ) {
        m_tmFloorZ = m_lineOpening.m_bottom;
        m_floorLine = &ld; // killough 8/1/98: remember floor linedef
        m_blockLine = &ld;
    }

    if (m_lineOpening.m_lowfloor < m_tmDropoffZ) m_tmDropoffZ = m_lineOpening.m_lowfloor;

    // if contacted a special line, add it to the list
    if (ld.special) {
        m_specHits.push_back(&ld);
    }

    return true;
}

bool Map::blockLinesIterator(int x, int y, std::function<bool(Linedef&)> func) {
    if (x < 0 || y < 0 || x >= m_blockmap.m_columns || y >= m_blockmap.m_rows) {
        return true;
    }

    size_t idx = y * m_blockmap.m_columns + x;

    if (m_game->m_mapFormat->polyobjs) {}

    auto& list = m_blockmap.m_blocklist.at(idx);
    size_t i = 0;
    if ((!m_game->hasDemoCompatibility() && !m_game->isMBF21()) || (m_game->isMBF21() && m_game->m_skipBlStart)) {
        i++;
    }
    for (; i < list.size(); i++) {
        assert(list[i] >= 0 && list[i] < m_linedefs.size());
        Linedef& line = m_linedefs[list[i]];
        if (line.validcount == m_validCount) continue;
        line.validcount = m_validCount;
        if (!func(line)) return false;
    }
    return true;
}

bool Map::blockLinesIterator2(int x, int y, std::function<bool(Linedef&)> func) {
    if (x < 0 || y < 0 || x >= m_blockmap.m_columns || y >= m_blockmap.m_rows) {
        return true;
    }

    size_t idx = y * m_blockmap.m_columns + x;

    if (m_game->m_mapFormat->polyobjs) {}

    auto& list = m_blockmap.m_blocklist.at(idx);
    size_t i = 0;
    if ((!m_game->hasDemoCompatibility() && !m_game->isMBF21()) || (m_game->isMBF21() && m_game->m_skipBlStart)) {
        i++;
    }
    for (; i < list.size(); i++) {
        assert(list[i] >= 0 && list[i] < m_linedefs.size());
        Linedef& line = m_linedefs[list[i]];
        if (line.validcount2 == m_validCount2) continue;
        line.validcount2 = m_validCount2;
        if (!func(line)) return false;
    }
    return true;
}

bool Map::blockThingsIterator(int x, int y, std::function<bool(Mobj*)> func) {
    Mobj* mobj;
    if (!(x < 0 || y < 0 || x >= m_blockmap.m_columns || y >= m_blockmap.m_rows))
        for (mobj = m_blockmap.m_blocklinks[y * m_blockmap.m_columns + x]; mobj; mobj = mobj->bnext)
            if (!func(mobj)) return false;
    return true;
}

SecNode* Map::addSecnode(Sector* s, Mobj* thing, SecNode* nextnode) {
    SecNode* node = nextnode;
    while (node) {
        if (node->m_sector == s) // Already have a node for this sector?
        {
            node->m_thing = thing; // Yes. Setting m_thing says 'keep it'.
            return nextnode;
        }
        node = node->m_tnext;
    }

    // Couldn't find an existing node for this sector. Add one at the head
    // of the list.

    node = SecNode::allocate();

    // killough 4/4/98, 4/7/98: mark new nodes unvisited.
    node->visited = 0;

    node->m_sector = s; // sector
    node->m_thing = thing; // mobj
    node->m_tprev = nullptr; // prev node on Thing thread
    node->m_tnext = nextnode; // next node on Thing thread
    if (nextnode) nextnode->m_tprev = node; // set back link on Thing

    // Add new node at head of sector thread starting at s->touching_thinglist

    node->m_sprev = nullptr; // prev node on sector thread
    node->m_snext = s->touching_thinglist; // next node on sector thread
    if (s->touching_thinglist) node->m_snext->m_sprev = node;
    s->touching_thinglist = node;
    return (node);
}

void Map::createSecnodeList(Mobj* thing, Fixed x, Fixed y) {
    Mobj* saved_tmthing = m_tmThing; /* cph - see comment at func end */
    Fixed saved_tmx = m_tmX, saved_tmy = m_tmY; /* ditto */

    // First, clear out the existing m_thing fields. As each node is
    // added or verified as needed, m_thing will be set properly. When
    // finished, delete all nodes where m_thing is still NULL. These
    // represent the sectors the Thing has vacated.

    SecNode* node = m_sectorList;
    while (node) {
        node->m_thing = nullptr;
        node = node->m_tnext;
    }

    m_tmThing = thing;

    m_tmX = x;
    m_tmY = y;

    m_tmBbox[BOXTOP] = y + m_tmThing->radius;
    m_tmBbox[BOXBOTTOM] = y - m_tmThing->radius;
    m_tmBbox[BOXRIGHT] = x + m_tmThing->radius;
    m_tmBbox[BOXLEFT] = x - m_tmThing->radius;

    m_validCount2++; // used to make sure we only process a line once

    int xl = getSafeBlockX(m_tmBbox[BOXLEFT] - m_blockmap.m_xOrigin);
    int xh = getSafeBlockX(m_tmBbox[BOXRIGHT] - m_blockmap.m_xOrigin);
    int yl = getSafeBlockY(m_tmBbox[BOXBOTTOM] - m_blockmap.m_yOrigin);
    int yh = getSafeBlockY(m_tmBbox[BOXTOP] - m_blockmap.m_yOrigin);

    for (int bx = xl; bx <= xh; bx++)
        for (int by = yl; by <= yh; by++) blockLinesIterator2(bx, by, [&](Linedef& l) { return ITGetSectors(l); });

    // Add the sector of the (x,y) point to sector_list.

    m_sectorList = addSecnode(thing->subsector->sector, thing, m_sectorList);

    // Now delete any nodes that won't be used. These are the ones where
    // m_thing is still NULL.

    node = m_sectorList;
    while (node) {
        if (node->m_thing == nullptr) {
            if (node == m_sectorList) m_sectorList = node->m_tnext;
            node = SecNode::deleteSecNode(node);
        } else
            node = node->m_tnext;
    }

    /* cph -
    * This is the strife we get into for using global variables. tmthing
    *  is being used by several different functions calling
    *  P_BlockThingIterator, including functions that can be called *from*
    *  P_BlockThingIterator. Using a global tmthing is not reentrant.
    * OTOH for Boom/MBF demos we have to preserve the buggy behavior.
    *  Fun. We restore its previous value unless we're in a Boom/MBF demo.
    */
    if (!m_game->m_prboomComp[PC_FORCE_LXDOOM_DEMO_COMPATIBILITY].state)
        if ((m_game->m_compLevel < boom_compatibility_compatibility) || (m_game->m_compLevel >= prboom_3_compatibility))
            m_tmThing = saved_tmthing;
    /* And, duh, the same for tmx/y - cph 2002/09/22
    * And for tmbbox - cph 2003/08/10 */
    if ((m_game->m_compLevel < boom_compatibility_compatibility) /* ||
      (compatibility_level >= prboom_4_compatibility) */) {
        m_tmX = saved_tmx, m_tmY = saved_tmy;
        if (m_tmThing) {
            m_tmBbox[BOXTOP] = m_tmY + m_tmThing->radius;
            m_tmBbox[BOXBOTTOM] = m_tmY - m_tmThing->radius;
            m_tmBbox[BOXRIGHT] = m_tmX + m_tmThing->radius;
            m_tmBbox[BOXLEFT] = m_tmX - m_tmThing->radius;
        }
    }
}

void Map::initSubsectorLines() {
    size_t count = 0;
    m_sslineIndices.resize(m_subsectors.size() + 1);

    for (size_t num = 0; num < m_subsectors.size(); num++) {
        auto& subsector = m_subsectors[num];
        size_t last = subsector.firstline + subsector.numlines;
        m_sslineIndices[num] = count;

        for (size_t i = subsector.firstline; i < last; i++) {
            auto& seg = m_segs[i];
            if (!seg.linedef) continue;
            seg.linedef->validcount = 0;
            seg.linedef->validcount2 = 0;
        }

        for (size_t i = subsector.firstline; i < last; i++) {
            auto& seg = m_segs[i];
            if (!seg.linedef || seg.linedef->validcount == 1) continue;
            seg.linedef->validcount = 1;
            count++;
        }
    }

    m_sslineIndices[m_subsectors.size()] = count;

    m_ssLines.resize(count);
    count = 0;

    for (size_t num = 0; num < m_subsectors.size(); num++) {
        auto& subsector = m_subsectors[num];
        size_t last = subsector.firstline + subsector.numlines;

        for (size_t i = subsector.firstline; i < last; i++) {
            auto& seg = m_segs[i];
            if (!seg.linedef) continue;
            seg.linedef->validcount = 0;
            seg.linedef->validcount2 = 0;
        }

        for (size_t i = subsector.firstline; i < last; i++) {
            auto& seg = m_segs[i];
            if (!seg.linedef || seg.linedef->validcount == 1) continue;
            seg.linedef->validcount = 1;

            auto& ssline = m_ssLines[count];
            ssline.seg = &seg;
            ssline.linedef = seg.linedef;

            ssline.x1 = seg.linedef->v1->m_x;
            ssline.y1 = seg.linedef->v1->m_y;
            ssline.x2 = seg.linedef->v2->m_x;
            ssline.y2 = seg.linedef->v2->m_y;
            ssline.bbox.m_box[0] = seg.linedef->m_bbox.m_box[0];
            ssline.bbox.m_box[1] = seg.linedef->m_bbox.m_box[1];
            ssline.bbox.m_box[2] = seg.linedef->m_bbox.m_box[2];
            ssline.bbox.m_box[3] = seg.linedef->m_bbox.m_box[3];

            count++;
        }
    }

    for (auto& line : m_linedefs) {
        line.validcount = 0;
        line.validcount2 = 0;
    }
}

bool Map::checkPosition(Mobj* thing, Fixed x, Fixed y) {
    Player* thingPlayer = thing->player;

    m_tmThing = thing;
    m_tmFlags = thing->flags;

    m_tmX = x;
    m_tmY = y;

    m_tmBbox.m_box[BOXTOP] = y + m_tmThing->radius;
    m_tmBbox.m_box[BOXBOTTOM] = y - m_tmThing->radius;
    m_tmBbox.m_box[BOXRIGHT] = x + m_tmThing->radius;
    m_tmBbox.m_box[BOXLEFT] = x - m_tmThing->radius;

    Sector* newsec = m_game->pointInSector(x, y);
    m_floorLine = m_blockLine = m_ceilingLine = nullptr; // killough 8/1/98

    // Whether object can get out of a sticky situation:
    m_tmUnstuck = thingPlayer && /* only players */
        thingPlayer->mo == thing && /* not voodoo dolls */
        m_game->hasMBFFeatures(); /* not under old demos */

    // The base floor / ceiling is from the sector
    // that contains the point.
    // Any contacted lines the step closer together
    // will adjust them.

    m_tmFloorZ = m_tmDropoffZ = newsec->floorheight;
    m_tmCeilingZ = newsec->ceilingheight;
    m_tmFloorpic = newsec->floorpic;
    m_validCount++;
    m_specHits.clear();

    if (m_tmFlags & MF_NOCLIP && (!m_game->isHexen() || !(m_tmFlags & MF_SKULLFLY))) {
        return true;
    }

    // Check things first, possibly picking things up.
    // The bounding box is extended by MAXRADIUS
    // because mobj_ts are grouped into mapblocks
    // based on their origin point, and can overlap
    // into adjacent blocks by up to MAXRADIUS units.

    int xl = getSafeBlockX(m_tmBbox.m_box[BOXLEFT] - m_blockmap.m_xOrigin - MAXRADIUS);
    int xh = getSafeBlockX(m_tmBbox.m_box[BOXRIGHT] - m_blockmap.m_xOrigin + MAXRADIUS);
    int yl = getSafeBlockY(m_tmBbox.m_box[BOXBOTTOM] - m_blockmap.m_yOrigin - MAXRADIUS);
    int yh = getSafeBlockY(m_tmBbox.m_box[BOXTOP] - m_blockmap.m_yOrigin + MAXRADIUS);

    m_blockingMobj = nullptr;

    for (int bx = xl; bx <= xh; bx++) {
        for (int by = yl; by <= yh; by++) {
            if (!blockThingsIterator(bx, by, [&](Mobj* mobj) { return ITCheckThing(mobj); })) {
                return false;
            }
        }
    }

    if (m_game->isHexen() && m_tmFlags & MF_NOCLIP) {
        return true;
    }

    m_blockingMobj = nullptr;

    // check lines

    xl = getSafeBlockX(m_tmBbox.m_box[BOXLEFT] - m_blockmap.m_xOrigin);
    xh = getSafeBlockX(m_tmBbox.m_box[BOXRIGHT] - m_blockmap.m_xOrigin);
    yl = getSafeBlockY(m_tmBbox.m_box[BOXBOTTOM] - m_blockmap.m_yOrigin);
    yh = getSafeBlockY(m_tmBbox.m_box[BOXTOP] - m_blockmap.m_yOrigin);

    // Fixes a vanilla bug where this is incremented in the wrong place
    // Prevents edge cases where lines aren't checked when they should be
    if (m_game->isMBF21()) {
        m_validCount++;
    }

    for (int bx = xl; bx <= xh; bx++) {
        for (int by = yl; by <= yh; by++) {
            if (!blockLinesIterator(bx, by, [&](Linedef& line) { return ITCheckLine(line); })) {
                return false; // doesn't fit
            }
        }
    }

    return true;
}

int Map::untouched(Linedef& line) {
    Fixed x, y;
    BoundingBox tmbbox;

    return (tmbbox.m_box[BOXRIGHT] = (x = m_tmThing->x) + m_tmThing->radius) <= line.m_bbox.m_box[BOXLEFT] ||
        (tmbbox.m_box[BOXLEFT] = x - m_tmThing->radius) >= line.m_bbox.m_box[BOXRIGHT] ||
        (tmbbox.m_box[BOXTOP] = (y = m_tmThing->y) + m_tmThing->radius) <= line.m_bbox.m_box[BOXBOTTOM] ||
        (tmbbox.m_box[BOXBOTTOM] = y - m_tmThing->radius) >= line.m_bbox.m_box[BOXTOP] ||
        m_game->m_mapFormat->boxOnLineSide(tmbbox, line) != -1;
}

bool Map::tryMove(Mobj* thing, Fixed x, Fixed y, int dropoff) {
    Player* thingPlayer = thing->player;

    // TODO player trail
    // if (map_trail_mode == map_trail_mode_include_collisions &&
    //     thing->player && thing->player->mo == thing)
    // {
    //     AM_updatePlayerTrail(x, y);
    // }

    // TODO hexen
    // if (hexen) return Hexen_P_TryMove(thing, x, y);

    m_fellDown = m_floatOk = false; // killough 11/98

    if (!checkPosition(thing, x, y)) { // Solid wall or thing
        if (m_game->isHeretic() || !m_blockingMobj || m_blockingMobj->player || !thingPlayer) {
            m_game->m_mapFormat->checkImpact(thing);
        }
        return false;
    }

    if (!(thing->flags & MF_NOCLIP)) {
        if (thing->flags & MF_FLY) {
            // When flying, slide up or down blocking lines until the actor
            // is not blocked.
            if (thing->z + thing->height > m_tmCeilingZ) {
                thing->momz = -8 * FRACUNIT;
                return false;
            } else if (thing->z < m_tmFloorZ && m_tmFloorZ - m_tmDropoffZ > 24 * FRACUNIT) {
                thing->momz = 8 * FRACUNIT;
                return false;
            }
        }
        // killough 7/26/98: reformatted slightly
        // killough 8/1/98: Possibly allow escape if otherwise stuck

        if (m_tmCeilingZ - m_tmFloorZ < thing->height || // doesn't fit
            // mobj must lower to fit
            (m_floatOk = true,
             !(thing->flags & MF_TELEPORT) && m_tmCeilingZ - thing->z < thing->height && !(thing->flags & MF_FLY) &&
                 !(thing->flags2 & MF2_FLY))) {
            m_game->m_mapFormat->checkImpact(thing);
            return m_tmUnstuck && !(m_ceilingLine && untouched(*m_ceilingLine)) &&
                !(m_floorLine && untouched(*m_floorLine));
        }

        if (thing->flags2 & MF2_FLY) {
            if (thing->z + thing->height > m_tmCeilingZ) {
                thing->momz = -8 * FRACUNIT;
                m_game->m_mapFormat->checkImpact(thing);
                return false;
            } else if (thing->z < m_tmFloorZ && m_tmFloorZ - m_tmDropoffZ > 24 * FRACUNIT) {
                thing->momz = 8 * FRACUNIT;
                m_game->m_mapFormat->checkImpact(thing);
                return false;
            }
        }

        if (!(thing->flags & MF_TELEPORT) && (!m_game->isHeretic() || thing->type != HERETIC_MT_MNTRFX2) &&
            m_tmFloorZ - thing->z > 24 * FRACUNIT) {
            // dsda_WatchLedgeImpact(thing, m_tmFloorZ);

            m_game->m_mapFormat->checkImpact(thing);
            return m_tmUnstuck && !(m_ceilingLine && untouched(*m_ceilingLine)) &&
                !(m_floorLine && untouched(*m_floorLine));
        }

        if (m_game->isHeretic() && m_tmFloorZ > thing->z) {
            m_game->m_mapFormat->checkImpact(thing);
        }

        /* killough 3/15/98: Allow certain objects to drop off
        * killough 7/24/98, 8/1/98:
        * Prevent monsters from getting stuck hanging off ledges
        * killough 10/98: Allow dropoffs in controlled circumstances
        * killough 11/98: Improve symmetry of clipping on stairs
        */
        if (!(thing->flags & (MF_DROPOFF | MF_FLOAT))) {
            bool ledgeblock =
                m_game->m_comp[comp_ledgeblock] && !(m_game->isMBF21() && thing->intflags & MIF_SCROLLING);

            if (m_game->m_comp[comp_dropoff] || ledgeblock) {
                // e6y
                // Fix demosync bug in mbf compatibility mode
                // There is no more desync on v2-2822.lmp/vrack2.wad
                // -force_no_dropoff command-line switch is for mbf_compatibility demos
                // recorded with prboom 2.2.2 - 2.4.7
                // Links:
                // http://competn.doom2.net/pub/sda/t-z/v2-2822.zip
                // http://www.doomworld.com/idgames/index.php?id=11138
                if ((ledgeblock || !dropoff ||
                     (!m_game->m_prboomComp[PC_NO_DROPOFF].state && m_game->hasMBFFeatures() &&
                      m_game->m_compLevel <= prboom_2_compatibility)) &&
                    (m_tmFloorZ - m_tmDropoffZ > 24 * FRACUNIT))
                    return false; // don't stand over a dropoff
            } else if (!dropoff ||
                       (dropoff == 2 && // large jump down (e.g. dogs)
                        (m_tmFloorZ - m_tmDropoffZ > 128 * FRACUNIT || !thing->target ||
                         thing->target->z > m_tmDropoffZ))) {
                if (!m_game->m_monkeys || !m_game->hasMBFFeatures()
                        ? m_tmFloorZ - m_tmDropoffZ > 24 * FRACUNIT
                        : thing->floorz - m_tmFloorZ > 24 * FRACUNIT || thing->dropoffz - m_tmDropoffZ > 24 * FRACUNIT)
                    return false;
            } else { /* dropoff allowed -- check for whether it fell more than 24 */
                m_fellDown = !(thing->flags & MF_NOGRAVITY) && thing->z - m_tmFloorZ > 24 * FRACUNIT;
            }
        }

        if (thing->flags & MF_BOUNCES && // killough 8/13/98
            !(thing->flags & (MF_MISSILE | MF_NOGRAVITY)) && !thing->isSentient() &&
            m_tmFloorZ - thing->z > 16 * FRACUNIT) {
            return false; // too big a step up for bouncers under gravity
        }

        // killough 11/98: prevent falling objects from going up too many steps
        if (thing->intflags & MIF_FALLING &&
            m_tmFloorZ - thing->z > Fixed::mul(thing->momx, thing->momx) + Fixed::mul(thing->momy, thing->momy)) {
            return false;
        }
    }

    // the move is ok,
    // so unlink from the old position and link into the new position

    thing->unlinkFromPosition();

    Fixed oldx = thing->x;
    Fixed oldy = thing->y;
    thing->floorz = m_tmFloorZ;
    thing->ceilingz = m_tmCeilingZ;
    thing->dropoffz = m_tmDropoffZ; // killough 11/98: keep track of dropoffs
    thing->x = x;
    thing->y = y;

    thing->linkFromPosition();

    if (thing->flags2 & MF2_FOOTCLIP && thing->getFloorType() != FLOOR_SOLID) {
        thing->flags2 |= MF2_FEETARECLIPPED;
    } else if (thing->flags2 & MF2_FEETARECLIPPED) {
        thing->flags2 &= ~MF2_FEETARECLIPPED;
    }

    // TODO map trail
    // if (map_trail_mode == map_trail_mode_ignore_collisions &&
    //     thing->player && thing->player->mo == thing)
    // {
    //     AM_updatePlayerTrail(x, y);
    // }

    // if any special lines were hit, do the effect

    if (!(thing->flags & (MF_TELEPORT | MF_NOCLIP))) {
        m_game->m_mapFormat->iterateSpechit(thing, oldx, oldy);
    }

    return true;
}

void Map::lineOpening(Linedef& linedef, const Mobj* actor) {
    if (linedef.sidenum[1] == NO_INDEX) { // single sided line
        m_lineOpening.m_range = 0;
        return;
    }

    m_lineOpening.m_frontsector = linedef.frontsector;
    m_lineOpening.m_backsector = linedef.backsector;

    if (m_lineOpening.m_frontsector->ceilingheight < m_lineOpening.m_backsector->ceilingheight) {
        m_lineOpening.m_top = m_lineOpening.m_frontsector->ceilingheight;
    } else {
        m_lineOpening.m_top = m_lineOpening.m_backsector->ceilingheight;
    }

    if (m_lineOpening.m_frontsector->floorheight > m_lineOpening.m_backsector->floorheight) {
        m_lineOpening.m_bottom = m_lineOpening.m_frontsector->floorheight;
        m_lineOpening.m_lowfloor = m_lineOpening.m_backsector->floorheight;
        m_tmFloorpic = m_lineOpening.m_frontsector->floorpic;
    } else {
        m_lineOpening.m_bottom = m_lineOpening.m_backsector->floorheight;
        m_lineOpening.m_lowfloor = m_lineOpening.m_frontsector->floorheight;
        m_tmFloorpic = m_lineOpening.m_backsector->floorpic;
    }

    m_lineOpening.m_abovemidtex = false;
    m_lineOpening.m_touchmidtex = false;

    if (actor && linedef.frontsector && linedef.backsector && linedef.flags & ML_3DMIDTEX) {
        lineOpening3dMidtex(linedef, actor);
    }

    m_lineOpening.m_range = m_lineOpening.m_top - m_lineOpening.m_bottom;
}

void Map::lineOpening3dMidtex(Linedef& line, const Mobj* actor) {
    if (line.flags & ML_3DMIDTEXIMPASSIBLE && actor->flags & (MF_MISSILE | MF_BOUNCES)) {
        return;
    }

    Fixed bottom3d, top3d;

    if (!getMidTexturePosition(line, 0, top3d, bottom3d)) {
        return;
    }

    if (actor->z + actor->height / 2 < (top3d + bottom3d) / 2) {
        m_lineOpening.m_top = bottom3d;
    } else {
        if (top3d > m_lineOpening.m_bottom) {
            m_lineOpening.m_bottom = top3d;
            m_lineOpening.m_abovemidtex = true;
        }
        m_lineOpening.m_touchmidtex = (abs(actor->z - top3d) < 24 * FRACUNIT);
    }
}

bool Map::getMidTexturePosition(const Linedef& line, int sideno, Fixed& top, Fixed& bottom) {
    if (line.sidenum[0] == NO_INDEX || line.sidenum[1] == NO_INDEX) {
        return false;
    }

    auto& side = m_sidedefs[line.sidenum[0]];

    if (!side.midtexture.m_texture) {
        return false;
    }

    auto& mid = side.midtexture.m_texture;

    if (line.flags & ML_DONTPEGBOTTOM) {
        bottom =
            side.rowoffset + side.rowoffset_mid + std::max(line.frontsector->floorheight, line.backsector->floorheight);
        top = bottom + mid->getHeight();
    } else {
        top = side.rowoffset + side.rowoffset_mid +
            std::min(line.frontsector->ceilingheight, line.backsector->ceilingheight);
        bottom = top - mid->getHeight();
    }

    return true;
}

Fixed Map::interceptVector(const Divline& v2, const Divline& v1) {
    if (m_game->m_compLevel < prboom_4_compatibility) {
        return interceptVector2(v2, v1);
    } else {
        /* cph - This was introduced at prboom_4_compatibility - no precision/overflow problems */
        int64_t den = (int64_t)v1.m_dy * v2.m_dx - (int64_t)v1.m_dx * v2.m_dy;
        den >>= 16;
        if (!den) {
            return 0;
        }
        return (Fixed)(((int64_t)(v1.m_x - v2.m_x) * v1.m_dy - (int64_t)(v1.m_y - v2.m_y) * v1.m_dx) / den);
    }
}

Fixed Map::interceptVector2(const Divline& v2, const Divline& v1) {
    Fixed den;
    return (den = Fixed::mul(v1.m_dy >> 8, v2.m_dx) - Fixed::mul(v1.m_dx >> 8, v2.m_dy))
        ? Fixed::div(Fixed::mul((v1.m_x - v2.m_x) >> 8, v1.m_dy) + Fixed::mul((v2.m_y - v1.m_y) >> 8, v1.m_dx), den)
        : Fixed(0);
}

bool Map::ITAddLineIntercepts(Linedef& ld) {
    int s1, s2;

    // avoid precision problems with two routines
    if (m_trace.m_dx > FRACUNIT * 16 || m_trace.m_dy > FRACUNIT * 16 || m_trace.m_dx < -FRACUNIT * 16 ||
        m_trace.m_dy < -FRACUNIT * 16) {
        s1 = m_game->m_mapFormat->pointOnDivlineSide(ld.v1->m_x, ld.v1->m_y, m_trace);
        s2 = m_game->m_mapFormat->pointOnDivlineSide(ld.v2->m_x, ld.v2->m_y, m_trace);
    } else {
        s1 = m_game->m_mapFormat->pointOnLineSide(m_trace.m_x, m_trace.m_y, ld);
        s2 = m_game->m_mapFormat->pointOnLineSide(m_trace.m_x + m_trace.m_dx, m_trace.m_y + m_trace.m_dy, ld);
    }

    if (s1 == s2) return true; // line isn't crossed

    // hit the line
    Divline dl(ld);

    Fixed frac = interceptVector(m_trace, dl);

    if (frac < 0) {
        return true; // behind source
    }

    Intercept intercept;
    intercept.m_frac = frac;
    intercept.m_isaline = true;
    intercept.m_d.line = &ld;
    m_intercepts.push_back(intercept);
    // TODO overrun ?
    // InterceptsOverrun(intercept_p - intercepts, intercept_p);//e6y

    return true; // continue
}

bool Map::ITAddThingIntercepts(Mobj* thing) {
    Fixed x1, y1;
    Fixed x2, y2;

    // check a corner to corner crossection for hit
    if ((m_trace.m_dx ^ m_trace.m_dy) > 0) {
        x1 = thing->x - thing->radius;
        y1 = thing->y + thing->radius;
        x2 = thing->x + thing->radius;
        y2 = thing->y - thing->radius;
    } else {
        x1 = thing->x - thing->radius;
        y1 = thing->y - thing->radius;
        x2 = thing->x + thing->radius;
        y2 = thing->y + thing->radius;
    }

    int s1 = m_game->m_mapFormat->pointOnDivlineSide(x1, y1, m_trace);
    int s2 = m_game->m_mapFormat->pointOnDivlineSide(x2, y2, m_trace);

    if (s1 == s2) {
        return true; // line isn't crossed
    }

    Divline dl;
    dl.m_x = x1;
    dl.m_y = y1;
    dl.m_dx = x2 - x1;
    dl.m_dy = y2 - y1;

    Fixed frac = interceptVector(m_trace, dl);

    if (frac < 0) {
        return true; // behind source
    }

    Intercept intercept;
    intercept.m_frac = frac;
    intercept.m_isaline = false;
    intercept.m_d.thing = thing;
    m_intercepts.push_back(intercept);

    // TODO overrun ?
    // InterceptsOverrun(intercept_p - intercepts, intercept_p);//e6y

    return true; // keep going
}

bool Map::traverseIntercepts(std::function<bool(Intercept&)> func, Fixed maxFrac) {
    Intercept* in = nullptr;
    int count = m_intercepts.size();
    while (count--) {
        Fixed dist = INT_MAX;
        for (auto& inter : m_intercepts) {
            if (inter.m_frac < dist) dist = (in = &inter)->m_frac;
        }
        if (dist > maxFrac) {
            return true; // checked everything in range
        }
        if (!func(*in)) {
            return false; // don't bother going farther
        }
        in->m_frac = INT_MAX;
    }
    return true; // everything was traversed
}

bool Map::PTRSlideTraverse(Intercept& in) {
    if (!in.m_isaline) {
        utils::abort("Map::PTRSlideTraverse: not a line?");
    }

    Linedef* li = in.m_d.line;

    auto isBlocking = [&]() {
        // the line does block movement,
        // see if it is closer than best so far
        if (in.m_frac < m_bestSlideFrac) {
            m_bestSlideFrac = in.m_frac;
            m_bestSlideLine = li;
        }

        return false; // stop
    };

    if (!(li->flags & ML_TWOSIDED)) {
        if (m_game->m_mapFormat->pointOnLineSide(m_slideMo->x, m_slideMo->y, *li)) {
            return true; // don't hit the back side
        }
        return isBlocking();
    }

    // defines a 'window' from one sector to another across a line

    lineOpening(*li, m_slideMo);

    if (m_lineOpening.m_range < m_slideMo->height) {
        return isBlocking(); // doesn't fit
    }

    if (m_lineOpening.m_top - m_slideMo->z < m_slideMo->height) {
        return isBlocking(); // mobj is too high
    }

    if (m_lineOpening.m_bottom - m_slideMo->z > 24 * FRACUNIT) {
        return isBlocking(); // too big a step up
    }

    // this line doesn't block movement
    return true;
}

bool Map::pathTraverse(Fixed x1, Fixed y1, Fixed x2, Fixed y2, int flags, std::function<bool(Intercept&)> fn) {
    // TODO
    // if (dsda_IntConfig(dsda_config_map_traces))
    // {
    // 	amlinetraces[cur_amlinetrace].x1 = x1;
    // 	amlinetraces[cur_amlinetrace].x2 = x2;
    // 	amlinetraces[cur_amlinetrace].y1 = y1;
    // 	amlinetraces[cur_amlinetrace].y2 = y2;
    // 	amlinetraces[cur_amlinetrace].when = leveltime;
    // 	cur_amlinetrace = (cur_amlinetrace + 1) % NUMAMLINETRACES;
    // }

    m_validCount++;
    // intercept_p = intercepts;
    m_intercepts.clear();

    if (!((x1 - m_blockmap.m_xOrigin) & (MAPBLOCKSIZE - 1))) x1 += FRACUNIT; // don't side exactly on a line

    if (!((y1 - m_blockmap.m_yOrigin) & (MAPBLOCKSIZE - 1))) y1 += FRACUNIT; // don't side exactly on a line

    m_trace.m_x = x1;
    m_trace.m_y = y1;
    m_trace.m_dx = x2 - x1;
    m_trace.m_dy = y2 - y1;

    Fixed xt1, yt1;
    Fixed xt2, yt2;
    Fixed xstep, ystep;
    Fixed partial;
    Fixed xintercept, yintercept;
    int mapx, mapy;
    int mapx1, mapy1;
    int mapxstep, mapystep;
    int count;

    if (m_game->comperr(comperr_blockmap)) {
        int64_t _x1, _x2, _y1, _y2;

        _x1 = (int64_t)x1 - m_blockmap.m_xOrigin;
        _y1 = (int64_t)y1 - m_blockmap.m_yOrigin;
        xt1 = (int)(_x1 >> MAPBLOCKSHIFT);
        yt1 = (int)(_y1 >> MAPBLOCKSHIFT);

        mapx1 = (int)(_x1 >> MAPBTOFRAC);
        mapy1 = (int)(_y1 >> MAPBTOFRAC);

        _x2 = (int64_t)x2 - m_blockmap.m_xOrigin;
        _y2 = (int64_t)y2 - m_blockmap.m_yOrigin;
        xt2 = (int)(_x2 >> MAPBLOCKSHIFT);
        yt2 = (int)(_y2 >> MAPBLOCKSHIFT);

        x1 -= m_blockmap.m_xOrigin;
        y1 -= m_blockmap.m_yOrigin;
        x2 -= m_blockmap.m_xOrigin;
        y2 -= m_blockmap.m_yOrigin;
    } else {
        x1 -= m_blockmap.m_xOrigin;
        y1 -= m_blockmap.m_yOrigin;
        xt1 = x1 >> MAPBLOCKSHIFT;
        yt1 = y1 >> MAPBLOCKSHIFT;

        mapx1 = x1 >> MAPBTOFRAC;
        mapy1 = y1 >> MAPBTOFRAC;

        x2 -= m_blockmap.m_xOrigin;
        y2 -= m_blockmap.m_yOrigin;
        xt2 = x2 >> MAPBLOCKSHIFT;
        yt2 = y2 >> MAPBLOCKSHIFT;
    }

    if (xt2 > xt1) {
        mapxstep = 1;
        partial = FRACUNIT - (mapx1 & (FRACUNIT - 1));
        ystep = Fixed::div(y2 - y1, std::abs(x2 - x1));
    } else if (xt2 < xt1) {
        mapxstep = -1;
        partial = mapx1 & (FRACUNIT - 1);
        ystep = Fixed::div(y2 - y1, std::abs(x2 - x1));
    } else {
        mapxstep = 0;
        partial = FRACUNIT;
        ystep = 256 * FRACUNIT;
    }

    yintercept = mapy1 + Fixed::mul(partial, ystep);

    if (yt2 > yt1) {
        mapystep = 1;
        partial = FRACUNIT - (mapy1 & (FRACUNIT - 1));
        xstep = Fixed::div(x2 - x1, std::abs(y2 - y1));
    } else if (yt2 < yt1) {
        mapystep = -1;
        partial = mapy1 & (FRACUNIT - 1);
        xstep = Fixed::div(x2 - x1, std::abs(y2 - y1));
    } else {
        mapystep = 0;
        partial = FRACUNIT;
        xstep = 256 * FRACUNIT;
    }

    xintercept = mapx1 + Fixed::mul(partial, xstep);

    // Step through map blocks.
    // Count is present to prevent a round off error
    // from skipping the break.

    mapx = xt1;
    mapy = yt1;

    for (count = 0; count < 64; count++) {
        if (flags & PT_ADDLINES &&
            !blockLinesIterator(mapx, mapy, [&](Linedef& line) { return ITAddLineIntercepts(line); })) {
            return false; // early out
        }

        if (flags & PT_ADDTHINGS &&
            !blockThingsIterator(mapx, mapy, [&](Mobj* thing) { return ITAddThingIntercepts(thing); })) {
            return false; // early out
        }

        if (mapx == xt2 && mapy == yt2) {
            break;
        }

        if ((yintercept >> FRACBITS) == mapy) {
            yintercept += ystep;
            mapx += mapxstep;
        } else if ((xintercept >> FRACBITS) == mapx) {
            xintercept += xstep;
            mapy += mapystep;
        }
    }

    // go through the sorted list
    return traverseIntercepts(fn, FRACUNIT);
}

void Map::hitSlideLine(Linedef& ld) {
    // Under icy conditions, if the angle of approach to the wall     //   V
    // is more than 45 degrees, then you'll bounce and lose half
    // your momentum. If less than 45 degrees, you'll slide along
    // the wall. 45 is arbitrary and is believable.

    // Check for the special cases of horz or vert walls.

    /* killough 10/98: only bounce if hit hard (prevents wobbling)
    * cph - DEMOSYNC - should only affect players in Boom demos? */

    bool icyFloor = false;

    //e6y
    if (m_game->hasMBFFeatures() || m_game->m_prboomComp[PC_PRBOOM_FRICTION].state) {
        icyFloor = approxDistance(m_tmXMove, m_tmYMove) > 4 * FRACUNIT &&
            m_game->m_variableFriction && // killough 8/28/98: calc friction on demand
            m_slideMo->z <= m_slideMo->floorz && m_slideMo->getFriction(nullptr) > ORIG_FRICTION;
    } else {
        Player* slidePlayer = m_slideMo->player;
        icyFloor = !m_game->hasCompatibility() && m_game->m_variableFriction && slidePlayer &&
            slidePlayer->m_onGround && m_slideMo->friction > ORIG_FRICTION;
    }

    if (ld.slopetype == ST_HORIZONTAL) {
        if (icyFloor && (std::abs(m_tmYMove) > std::abs(m_tmXMove))) {
            m_tmXMove.m_value /= 2; // absorb half the momentum
            m_tmYMove = -m_tmYMove / 2;
            m_slideMo->startSound(sfx_oof);
        } else {
            m_tmYMove = 0; // no more movement in the Y direction
        }
        return;
    }

    if (ld.slopetype == ST_VERTICAL) {
        if (icyFloor && (std::abs(m_tmXMove) > std::abs(m_tmYMove))) {
            m_tmXMove = -m_tmXMove / 2; // absorb half the momentum
            m_tmYMove.m_value /= 2;
            m_slideMo->startSound(sfx_oof);
        } else { // phares
            m_tmXMove = 0; // no more movement in the X direction
        }
        return;
    }

    // The wall is angled. Bounce if the angle of approach is         // phares
    // less than 45 degrees.                                          // phares

    int side = m_game->m_mapFormat->pointOnLineSide(m_slideMo->x, m_slideMo->y, ld);

    Angle lineangle = m_game->pointToAngle2(0, 0, ld.dx, ld.dy);
    if (side == 1) lineangle.m_value += ANG180;
    Angle moveangle = m_game->pointToAngle2(0, 0, m_tmXMove, m_tmYMove);

    // killough 3/2/98:
    // The moveangle+=10 breaks v1.9 demo compatibility in
    // some demos, so it needs demo_compatibility switch.

    if (!m_game->hasDemoCompatibility()) {
        moveangle.m_value += 10; // prevents sudden path reversal due to // phares
        // rounding error                               //   |
        //   V
    }
    Angle deltaangle = moveangle - lineangle;
    Fixed movelen = approxDistance(m_tmXMove, m_tmYMove);
    if (icyFloor && (deltaangle > ANG45) && (deltaangle < ANG90 + ANG45)) {
        moveangle = lineangle - deltaangle;
        movelen.m_value /= 2; // absorb
        m_slideMo->startSound(sfx_oof);
        moveangle.m_value >>= ANGLETOFINESHIFT;
        m_tmXMove = Fixed::mul(movelen, m_game->m_fineCosine[moveangle]);
        m_tmYMove = Fixed::mul(movelen, m_game->m_fineSine[moveangle]);
    } //   ^
    else //   |
    { // phares
        if (deltaangle > ANG180) {
            deltaangle.m_value += ANG180;
        }

        lineangle.m_value >>= ANGLETOFINESHIFT;
        deltaangle.m_value >>= ANGLETOFINESHIFT;
        Fixed newlen = Fixed::mul(movelen, m_game->m_fineCosine[deltaangle]);
        m_tmXMove = Fixed::mul(newlen, m_game->m_fineCosine[lineangle]);
        m_tmYMove = Fixed::mul(newlen, m_game->m_fineSine[lineangle]);
    } // phares
}

void Map::slideMove(Mobj* mo) {
    int hitcount = 3;

    m_slideMo = mo; // the object that's sliding

    do {
        Fixed leadx, leady, trailx, traily;

        if (!--hitcount) {
            goto stairstep; // don't loop forever
        }

        // trace along the three leading corners

        if (mo->momx > 0) {
            leadx = mo->x + mo->radius, trailx = mo->x - mo->radius;
        } else {
            leadx = mo->x - mo->radius, trailx = mo->x + mo->radius;
        }

        if (mo->momy > 0) {
            leady = mo->y + mo->radius, traily = mo->y - mo->radius;
        } else {
            leady = mo->y - mo->radius, traily = mo->y + mo->radius;
        }

        m_bestSlideFrac = FRACUNIT + 1;

        pathTraverse(leadx, leady, leadx + mo->momx, leady + mo->momy, PT_ADDLINES, [&](Intercept& in) {
            return PTRSlideTraverse(in);
        });
        pathTraverse(trailx, leady, trailx + mo->momx, leady + mo->momy, PT_ADDLINES, [&](Intercept& in) {
            return PTRSlideTraverse(in);
        });
        pathTraverse(leadx, traily, leadx + mo->momx, traily + mo->momy, PT_ADDLINES, [&](Intercept& in) {
            return PTRSlideTraverse(in);
        });

        // move up to the wall

        if (m_bestSlideFrac == FRACUNIT + 1) {
            // the move must have hit the middle, so stairstep

        stairstep:
            /* killough 3/15/98: Allow objects to drop off ledges
                *
                * phares 5/4/98: kill momentum if you can't move at all
                * This eliminates player bobbing if pressed against a wall
                * while on ice.
                *
                * killough 10/98: keep buggy code around for old Boom demos
                *
                * cph 2000/09//23: buggy code was only in Boom v2.01
                */

            if (!tryMove(mo, mo->x, mo->y + mo->momy, true)) {
                if (!tryMove(mo, mo->x + mo->momx, mo->y, true)) {
                    if (m_game->m_compLevel == boom_201_compatibility) {
                        mo->momx = mo->momy = 0;
                    }
                }
            }

            break;
        }

        // fudge a bit to make sure it doesn't hit

        if ((m_bestSlideFrac -= 0x800) > 0) {
            Fixed newx = Fixed::mul(mo->momx, m_bestSlideFrac);
            Fixed newy = Fixed::mul(mo->momy, m_bestSlideFrac);

            // killough 3/15/98: Allow objects to drop off ledges

            if (!tryMove(mo, mo->x + newx, mo->y + newy, true)) {
                goto stairstep;
            }
        }

        // Now continue along the wall.
        // First calculate remainder.

        m_bestSlideFrac = FRACUNIT - (m_bestSlideFrac + 0x800);

        if (m_bestSlideFrac > FRACUNIT) {
            m_bestSlideFrac = FRACUNIT;
        }

        if (m_bestSlideFrac <= 0) {
            break;
        }

        m_tmXMove = Fixed::mul(mo->momx, m_bestSlideFrac);
        m_tmYMove = Fixed::mul(mo->momy, m_bestSlideFrac);

        hitSlideLine(*m_bestSlideLine); // clip the moves

        mo->momx = m_tmXMove;
        mo->momy = m_tmYMove;

        Player* moPlayer = mo->player;

        /* killough 10/98: affect the bobbing the same way (but not voodoo dolls)
        * cph - DEMOSYNC? */
        if (!m_game->isRaven() && moPlayer && moPlayer->mo == mo) {
            if (std::abs(moPlayer->playerMomx) > std::abs(m_tmXMove)) moPlayer->playerMomx = m_tmXMove;
            if (std::abs(moPlayer->playerMomy) > std::abs(m_tmYMove)) moPlayer->playerMomy = m_tmYMove;
        }
    } // killough 3/15/98: Allow objects to drop off ledges:
    while (!tryMove(mo, mo->x + m_tmXMove, mo->y + m_tmYMove, true));
}

bool Map::PTRBounceTraverse(Intercept& in) {
    if (!in.m_isaline) {
        utils::abort("Map::PTRBounceTraverse: not a line?");
    }

    Linedef* li = in.m_d.line;

    auto bounceBlocking = [&]() {
        // the line does block movement, see if it is closer than best so far
        if (in.m_frac < m_bestSlideFrac) {
            m_bestSlideFrac = in.m_frac;
            m_bestSlideLine = li;
        }
        return false; // stop
    };

    if (li->flags & ML_BLOCKEVERYTHING) {
        return bounceBlocking();
    }

    if (!(li->flags & ML_TWOSIDED)) {
        if (m_game->m_mapFormat->pointOnLineSide(m_slideMo->x, m_slideMo->y, *li)) {
            return true; // don't hit the back side
        }
        return bounceBlocking();
    }

    lineOpening(*li, m_slideMo); // set open

    if (m_lineOpening.m_range < m_slideMo->height) {
        return bounceBlocking(); // doesn't fit
    }

    if (m_lineOpening.m_top - m_slideMo->z < m_slideMo->height) return bounceBlocking(); // mobj is too high
    return true; // this line doesn't block movement
}

void Map::bounceWall(Mobj* mo) {
    Fixed leadx, leady;

    m_slideMo = mo;

    //
    // trace along the three leading corners
    //
    if (mo->momx > 0) {
        leadx = mo->x + mo->radius;
    } else {
        leadx = mo->x - mo->radius;
    }
    if (mo->momy > 0) {
        leady = mo->y + mo->radius;
    } else {
        leady = mo->y - mo->radius;
    }
    m_bestSlideFrac = FRACUNIT + 1;
    pathTraverse(leadx, leady, leadx + mo->momx, leady + mo->momy, PT_ADDLINES, [&](Intercept& in) {
        return PTRBounceTraverse(in);
    });

    int side = m_game->m_mapFormat->pointOnLineSide(mo->x, mo->y, *m_bestSlideLine);
    Angle lineangle = m_game->pointToAngle2(0, 0, m_bestSlideLine->dx, m_bestSlideLine->dy);
    if (side == 1) {
        lineangle.m_value += ANG180;
    }
    Angle moveangle = m_game->pointToAngle2(0, 0, mo->momx, mo->momy);
    Angle deltaangle = (2 * lineangle) - moveangle;

    lineangle.m_value >>= ANGLETOFINESHIFT;
    deltaangle.m_value >>= ANGLETOFINESHIFT;

    Fixed movelen = approxDistance(mo->momx, mo->momy);
    movelen = Fixed::mul(movelen, 0.75 * FRACUNIT); // friction
    if (movelen < FRACUNIT) {
        movelen = 2 * FRACUNIT;
    }
    mo->momx = Fixed::mul(movelen, m_game->m_fineCosine[deltaangle]);
    mo->momy = Fixed::mul(movelen, m_game->m_fineSine[deltaangle]);
}

bool Map::ITApplyTorque(Linedef& ld) {
    if (ld.backsector && // If thing touches two-sided pivot linedef
        (ld.dx || ld.dy) && // Torque is undefined if the line has no length
        m_tmBbox[BOXRIGHT] > ld.m_bbox[BOXLEFT] && m_tmBbox[BOXLEFT] < ld.m_bbox[BOXRIGHT] &&
        m_tmBbox[BOXTOP] > ld.m_bbox[BOXBOTTOM] && m_tmBbox[BOXBOTTOM] < ld.m_bbox[BOXTOP] &&
        m_game->m_mapFormat->boxOnLineSide(m_tmBbox, ld) == -1) {
        Mobj* mo = m_tmThing;

        Fixed dist = // lever arm
            +(ld.dx >> FRACBITS) * (mo->y >> FRACBITS) - (ld.dy >> FRACBITS) * (mo->x >> FRACBITS) -
            (ld.dx >> FRACBITS) * (ld.v1->m_y >> FRACBITS) + (ld.dy >> FRACBITS) * (ld.v1->m_x >> FRACBITS);

        if (dist < 0 ? // dropoff direction
                ld.frontsector->floorheight < mo->z && ld.backsector->floorheight >= mo->z
                     : ld.backsector->floorheight < mo->z && ld.frontsector->floorheight >= mo->z) {
            /* At this point, we know that the object straddles a two-sided
        * linedef, and that the object's center of mass is above-ground.
        */

            Fixed x = std::abs(ld.dx), y = std::abs(ld.dy);

            if (y > x) {
                Fixed t = x;
                x = y;
                y = t;
            }

            y = m_game->m_fineSine[(m_game->m_tanToAngle[Fixed::div(y, x) >> DBITS] + ANG90) >> ANGLETOFINESHIFT];

            /* Momentum is proportional to distance between the
        * object's center of mass and the pivot linedef.
        *
        * It is scaled by 2^(OVERDRIVE - gear). When gear is
        * increased, the momentum gradually decreases to 0 for
        * the same amount of pseudotorque, so that oscillations
        * are prevented, yet it has a chance to reach equilibrium.
        */
            dist = Fixed::div(
                Fixed::mul(dist, (mo->gear < OVERDRIVE) ? y << -(mo->gear - OVERDRIVE) : y >> +(mo->gear - OVERDRIVE)),
                x);

            /* Apply momentum away from the pivot linedef. */

            x = Fixed::mul(ld.dy, dist);
            y = Fixed::mul(ld.dx, dist);

            /* Avoid moving too fast all of a sudden (step into "overdrive") */

            dist = Fixed::mul(x, x) + Fixed::mul(y, y);

            while (dist > FRACUNIT * 4 && mo->gear < MAXGEAR)
                ++mo->gear, x.m_value >>= 1, y.m_value >>= 1, dist.m_value >>= 1;

            mo->momx -= x;
            mo->momy += y;
        }
    }
    return true;
}

void Map::applyTorque(Mobj* mo) {
    int xl = getSafeBlockX((m_tmBbox[BOXLEFT] = mo->x - mo->radius) - m_blockmap.m_xOrigin);
    int xh = getSafeBlockX((m_tmBbox[BOXRIGHT] = mo->x + mo->radius) - m_blockmap.m_xOrigin);
    int yl = getSafeBlockY((m_tmBbox[BOXBOTTOM] = mo->y - mo->radius) - m_blockmap.m_yOrigin);
    int yh = getSafeBlockY((m_tmBbox[BOXTOP] = mo->y + mo->radius) - m_blockmap.m_yOrigin);
    int bx, by, flags = mo->intflags; //Remember the current state, for gear-change

    m_tmThing = mo;
    m_validCount++; /* prevents checking same line twice */

    for (bx = xl; bx <= xh; bx++) {
        for (by = yl; by <= yh; by++) {
            blockLinesIterator(bx, by, [&](Linedef& ld) { return ITApplyTorque(ld); });
        }
    }

    /* If any momentum, mark object as 'falling' using engine-internal flags */
    if (mo->momx | mo->momy)
        mo->intflags |= MIF_FALLING;
    else // Clear the engine-internal flag indicating falling object.
        mo->intflags &= ~MIF_FALLING;

    /* If the object has been moving, step up the gear.
   * This helps reach equilibrium and avoid oscillations.
   *
   * Doom has no concept of potential energy, much less
   * of rotation, so we have to creatively simulate these
   * systems somehow :)
   */

    if (!((mo->intflags | flags) & MIF_FALLING)) // If not falling for a while,
        mo->gear = 0; // Reset it to full strength
    else if (mo->gear < MAXGEAR) // Else if not at max gear,
        mo->gear++; // move up a gear
}

int Map::getMoveFactor(Mobj* mo, int* frictionp) {
    int movefactor, friction;

    //e6y
    if (!m_game->hasMBFFeatures() && !m_game->m_prboomComp[PC_PRBOOM_FRICTION].state) {
        int momentum;

        movefactor = ORIG_FRICTION_FACTOR;

        if (!m_game->hasCompatibility() && m_game->m_variableFriction && !(mo->flags & (MF_NOGRAVITY | MF_NOCLIP))) {
            friction = mo->friction;
            if (friction == ORIG_FRICTION) // normal floor
                ;
            else if (friction > ORIG_FRICTION) // ice
            {
                movefactor = mo->movefactor;
                ((Mobj*)mo)->movefactor = ORIG_FRICTION_FACTOR; // reset
            } else // sludge
            {
                // phares 3/11/98: you start off slowly, then increase as
                // you get better footing

                momentum = (approxDistance(mo->momx, mo->momy));
                movefactor = mo->movefactor;
                if (momentum > MORE_FRICTION_MOMENTUM << 2)
                    movefactor <<= 3;

                else if (momentum > MORE_FRICTION_MOMENTUM << 1)
                    movefactor <<= 2;

                else if (momentum > MORE_FRICTION_MOMENTUM)
                    movefactor <<= 1;

                ((Mobj*)mo)->movefactor = ORIG_FRICTION_FACTOR; // reset
            }
        } //     ^

        return (movefactor); //     |
    }

    // If the floor is icy or muddy, it's harder to get moving. This is where
    // the different friction factors are applied to 'trying to move'. In
    // p_mobj.c, the friction factors are applied as you coast and slow down.

    if ((friction = mo->getFriction(&movefactor)) < ORIG_FRICTION) {
        // phares 3/11/98: you start off slowly, then increase as
        // you get better footing

        int momentum = approxDistance(mo->momx, mo->momy);

        if (momentum > MORE_FRICTION_MOMENTUM << 2)
            movefactor <<= 3;
        else if (momentum > MORE_FRICTION_MOMENTUM << 1)
            movefactor <<= 2;
        else if (momentum > MORE_FRICTION_MOMENTUM)
            movefactor <<= 1;
    }

    if (frictionp) *frictionp = friction;

    return movefactor;
}

bool Map::changeSector(Sector* sector, int crunch) {
    int x;
    int y;

    m_noFit = false;
    m_crushChange = crunch;

    if (m_crushChange == STAIRS_UNINITIALIZED_CRUSH_FIELD_VALUE) m_crushChange = DOOM_CRUSH;

    // ARRGGHHH!!!!
    // This is horrendously slow!!!
    // killough 3/14/98

    // re-check heights for all things near the moving sector

    for (x = sector->blockbox[BOXLEFT]; x <= sector->blockbox[BOXRIGHT]; x++)
        for (y = sector->blockbox[BOXBOTTOM]; y <= sector->blockbox[BOXTOP]; y++)
            blockThingsIterator(x, y, [&](Mobj* mob) { return ITChangeSector(mob); });

    return m_noFit;
}

bool Map::ITChangeSector(Mobj* thing) {
    if (thingHeightClip(thing)) return true; // keep checking

    // crunch bodies to giblets

    if (thing->health <= 0) {
        if (m_game->isHexen()) {
            if ((thing->flags & MF_CORPSE)) {
                if (thing->flags & MF_NOBLOOD) {
                    m_game->m_playManager.removeMobj(Mobj::ref(thing));
                } else {
                    if (thing->state != &m_game->m_states[HEXEN_S_GIBS1]) {
                        thing->setState(HEXEN_S_GIBS1);
                        thing->height = 0;
                        thing->radius = 0;
                        thing->startSound(hexen_sfx_player_falling_splat);
                    }
                }
                return true; // keep checking
            }
        } else {
            if (!m_game->isHeretic()) thing->setState(S_GIBS);

            if (m_game->m_compLevel != doom_12_compatibility) {
                thing->flags &= ~MF_SOLID;
            }
            thing->height = 0;
            thing->radius = 0;
            thing->color = thing->info->m_bloodcolor;
            return true; // keep checking
        }
    }

    // crunch dropped items

    if (thing->flags & MF_DROPPED) {
        m_game->m_playManager.removeMobj(Mobj::ref(thing));

        // keep checking
        return true;
    }

    /* killough 11/98: kill touchy things immediately */
    if (thing->flags & MF_TOUCHY && (thing->intflags & MIF_ARMED || thing->isSentient())) {
        thing->dealDamage(nullptr, nullptr, thing->health); // kill object
        return true; // keep checking
    }

    if (!(thing->flags & MF_SHOOTABLE)) {
        // assume it is bloody gibs or something
        return true;
    }

    m_noFit = true;

    if (m_crushChange > 0 && !(m_game->m_playManager.m_levelTime & 3)) {
        int t;

        thing->dealDamage(nullptr, nullptr, m_crushChange);
        // dsda_WatchCrush(thing, m_crushChange);

        if (!m_game->isHexen() || (!(thing->flags & MF_NOBLOOD) && !(thing->flags2 & MF2_INVULNERABLE))) {
            // spray blood in a random direction
            auto mo =
                m_game->m_playManager.spawnMobj(thing->x, thing->y, thing->z + thing->height / 2, m_game->m_mtBlood);
            mo->color = thing->info->m_bloodcolor;

            /* killough 8/10/98: remove dependence on order of evaluation */
            t = m_game->m_rng.random(pr_crush);
            mo->momx = (t - m_game->m_rng.random(pr_crush)) << 12;
            t = m_game->m_rng.random(pr_crush);
            mo->momy = (t - m_game->m_rng.random(pr_crush)) << 12;
        }
    }

    // keep checking (crush other things)
    return true;
}

bool Map::thingHeightClip(Mobj* thing) {
    bool onfloor = (thing->z == thing->floorz);

    checkPosition(thing, thing->x, thing->y);

    /* what about stranding a monster partially off an edge?
   * killough 11/98: Answer: see below (upset balance if hanging off ledge)
   */

    thing->floorz = m_tmFloorZ;
    thing->ceilingz = m_tmCeilingZ;
    thing->dropoffz = m_tmDropoffZ; /* killough 11/98: remember dropoffs */
    thing->floorpic = m_tmFloorpic;

    if (onfloor) {
        // walking monsters rise and fall with the floor
        if (!m_game->isHexen() || (thing->z - thing->floorz < 9 * FRACUNIT) || (thing->flags & MF_NOGRAVITY))
            thing->z = thing->floorz;

        /* killough 11/98: Possibly upset balance of objects hanging off ledges */
        if (thing->intflags & MIF_FALLING && thing->gear >= MAXGEAR) thing->gear = 0;
    } else {
        // don't adjust a floating monster unless forced to

        if (thing->z + thing->height > thing->ceilingz) thing->z = thing->ceilingz - thing->height;
    }

    return thing->ceilingz - thing->floorz >= thing->height;
}

bool Map::checkSector(Sector* sector, int crunch) {
    if (m_game->m_comp[comp_floors]) /* use the old routine for old demos though */
        return changeSector(sector, crunch);

    m_noFit = false;
    m_crushChange = crunch;

    if (m_crushChange == STAIRS_UNINITIALIZED_CRUSH_FIELD_VALUE) m_crushChange = DOOM_CRUSH;

    // killough 4/4/98: scan list front-to-back until empty or exhausted,
    // restarting from beginning after each thing is processed. Avoids
    // crashes, and is sure to examine all things in the sector, and only
    // the things which are in the sector, until a steady-state is reached.
    // Things can arbitrarily be inserted and removed and it won't mess up.
    //
    // killough 4/7/98: simplified to avoid using complicated counter

    // Mark all things invalid

    SecNode* n;
    for (n = sector->touching_thinglist; n; n = n->m_snext) n->visited = false;

    do {
        for (n = sector->touching_thinglist; n; n = n->m_snext) // go through list
            if (!n->visited) // unprocessed thing found
            {
                n->visited = true; // mark thing as processed
                if (!(n->m_thing->flags & MF_NOBLOCKMAP)) //jff 4/7/98 don't do these
                    ITChangeSector(n->m_thing); // process it
                break; // exit and start over
            }
    } while (n); // repeat from scratch until all things left are marked valid

    return m_noFit;
}

void Map::useLines(Player* player) {
    Mobj* mo = player->mo.get();
    m_useThing = mo;

    int angle = mo->angle >> ANGLETOFINESHIFT;

    Fixed x1 = mo->x;
    Fixed y1 = mo->y;
    Fixed x2 = x1 + (USERANGE >> FRACBITS) * m_game->m_fineCosine[angle];
    Fixed y2 = y1 + (USERANGE >> FRACBITS) * m_game->m_fineSine[angle];

    // old code:
    //
    // P_PathTraverse ( x1, y1, x2, y2, PT_ADDLINES, PTR_UseTraverse );
    //
    // This added test makes the "oof" sound work on 2s lines -- killough:

    if (pathTraverse(x1, y1, x2, y2, PT_ADDLINES, [&](Intercept& i) { return PTRUseTraverse(i); })) {
        if (!m_game->m_comp[comp_sound] &&
            !pathTraverse(x1, y1, x2, y2, PT_ADDLINES, [&](Intercept& in) { return PTRNoWayTraverse(in); }))
            m_game->startSound(m_useThing, sfx_noway);
    }
}

bool Map::PTRUseTraverse(Intercept& in) {
    int side;

    if (!in.m_d.line->special) {
        int sound;

        if (in.m_d.line->flags & (ML_BLOCKEVERYTHING | ML_BLOCKUSE)) {
            m_lineOpening.m_range = 0;
        } else {
            lineOpening(*in.m_d.line, nullptr);
        }

        if (m_lineOpening.m_range <= 0) {
            if (m_game->isHexen() && m_useThing->player) {
                switch (m_useThing->player->pclass) {
                case PCLASS_FIGHTER:
                    sound = hexen_sfx_player_fighter_failed_use;
                    break;
                case PCLASS_CLERIC:
                    sound = hexen_sfx_player_cleric_failed_use;
                    break;
                case PCLASS_MAGE:
                    sound = hexen_sfx_player_mage_failed_use;
                    break;
                case PCLASS_PIG:
                    sound = hexen_sfx_pig_active1;
                    break;
                default:
                    sound = hexen_sfx_None;
                    break;
                }
                m_useThing->startSound(sound);
            } else if (!m_game->isHeretic()) {
                m_game->startSound(m_useThing, sfx_noway);
            }

            // can't use through a wall
            return false;
        }

        if (m_game->isHexen() && m_useThing->player) {
            Fixed pheight = m_useThing->z + (m_useThing->height / 2);
            if ((m_lineOpening.m_top < pheight) || (m_lineOpening.m_bottom > pheight)) {
                switch (m_useThing->player->pclass) {
                case PCLASS_FIGHTER:
                    sound = hexen_sfx_player_fighter_failed_use;
                    break;
                case PCLASS_CLERIC:
                    sound = hexen_sfx_player_cleric_failed_use;
                    break;
                case PCLASS_MAGE:
                    sound = hexen_sfx_player_mage_failed_use;
                    break;
                case PCLASS_PIG:
                    sound = hexen_sfx_pig_active1;
                    break;
                default:
                    sound = hexen_sfx_None;
                    break;
                }
                m_useThing->startSound(sound);
            }
        }

        // not a special line, but keep checking

        return true;
    }

    side = 0;
    if (m_game->m_mapFormat->pointOnLineSide(m_useThing->x, m_useThing->y, *in.m_d.line) == 1) side = 1;

    //  return false;   // don't use back side

    m_game->m_playManager.useSpecialLine(m_useThing, in.m_d.line, side, false);

    //WAS can't use for than one special line in a row
    //jff 3/21/98 NOW multiple use allowed with enabling line flag

    return (!m_game->hasDemoCompatibility() && ((in.m_d.line->flags & ML_PASSUSE) || m_game->comperr(comperr_passuse)))
        ? //e6y
        true
        : false;
}

Sector* Map::getSectorAtNullAddress() {
    // static int null_sector_is_initialized = false; TODO overflow
    // static Sector null_sector;

    // if (m_game->hasDemoCompatibility() && EMULATE(OVERFLOW_MISSEDBACKSIDE)) {
    //     if (!null_sector_is_initialized) {
    //         memset(&null_sector, 0, sizeof(null_sector));
    //         null_sector.flags = nullptr_SECTOR;
    //         GetMemoryValue(0, &null_sector.floorheight, 4);
    //         GetMemoryValue(4, &null_sector.ceilingheight, 4);
    //         null_sector_is_initialized = true;
    //     }

    //     return &null_sector;
    // }

    return nullptr;
}

Fixed Map::aimLineAttack(Mobj* t1, Angle angle, Fixed distance, uint64_t mask) {
    t1 = Mobj::substNullMobj(Mobj::ref(t1), m_game).get();

    angle.m_value >>= ANGLETOFINESHIFT;
    m_shootThing = t1;

    Fixed x2 = t1->x + (distance >> FRACBITS) * m_game->m_fineCosine[angle];
    Fixed y2 = t1->y + (distance >> FRACBITS) * m_game->m_fineSine[angle];
    m_shootZ = t1->z + (t1->height >> 1) + 8 * FRACUNIT;

    // can't shoot outside view angles

    m_topSlope = 100 * FRACUNIT / 160;
    m_bottomSlope = -100 * FRACUNIT / 160;

    m_attackRange = distance;
    m_lineTarget = nullptr;

    /* killough 8/2/98: prevent friends from aiming at friends */
    m_aimFlagsMask = mask;

    pathTraverse(t1->x, t1->y, x2, y2, PT_ADDLINES | PT_ADDTHINGS, [&](Intercept& in) { return PTRAimTraverse(in); });

    if (m_lineTarget) return m_aimSlope;

    return 0;
}

bool Map::PTRAimTraverse(Intercept& in) {
    if (in.m_isaline) {
        Linedef* li = in.m_d.line;

        if (!(li->flags & (ML_TWOSIDED | ML_BLOCKEVERYTHING))) return false; // stop

        // Crosses a two sided line.
        // A two sided line will restrict
        // the possible target ranges.

        lineOpening(*li, nullptr);

        if (m_lineOpening.m_bottom >= m_lineOpening.m_top) return false; // stop

        Fixed dist = Fixed::mul(m_attackRange, in.m_frac);

        // e6y: emulation of missed back side on two-sided lines.
        // backsector can be NULL if overrun_missedbackside_emulate is 1
        if (!li->backsector || li->frontsector->floorheight != li->backsector->floorheight) {
            Fixed slope = Fixed::div(m_lineOpening.m_bottom - m_shootZ, dist);
            if (slope > m_bottomSlope) m_bottomSlope = slope;
        }

        // e6y: emulation of missed back side on two-sided lines.
        if (!li->backsector || li->frontsector->ceilingheight != li->backsector->ceilingheight) {
            Fixed slope = Fixed::div(m_lineOpening.m_top - m_shootZ, dist);
            if (slope < m_topSlope) m_topSlope = slope;
        }

        if (m_topSlope <= m_bottomSlope) return false; // stop

        return true; // shot continues
    }

    // shoot a thing

    Mobj* th = in.m_d.thing;
    if (th == m_shootThing) return true; // can't shoot self

    if (!(th->flags & MF_SHOOTABLE)) return true; // corpse or something

    if (m_game->isHeretic() && th->type == HERETIC_MT_POD) return true; // Can't auto-aim at pods

    Player* thPlayer = th->player;
    if (m_game->isHexen() && thPlayer && m_game->m_netGame &&
        !m_game->m_deathmatch) { // don't aim at fellow co-op players
        return true;
    }

    /* killough 7/19/98, 8/2/98:
   * friends don't aim at friends (except players), at least not first
   */
    if (th->flags & m_shootThing->flags & m_aimFlagsMask && !thPlayer) return true;

    // check angles to see if the thing can be aimed at

    Fixed dist = Fixed::mul(m_attackRange, in.m_frac);
    Fixed thingtopslope = Fixed::div(th->z + th->height - m_shootZ, dist);

    if (thingtopslope < m_bottomSlope) return true; // shot over the thing

    Fixed thingbottomslope = Fixed::div(th->z - m_shootZ, dist);

    if (thingbottomslope > m_topSlope) return true; // shot under the thing

    // this thing can be hit!

    if (thingtopslope > m_topSlope) thingtopslope = m_topSlope;

    if (thingbottomslope < m_bottomSlope) thingbottomslope = m_bottomSlope;

    m_aimSlope = (thingtopslope + thingbottomslope) / 2;
    m_lineTarget = th;

    return false; // don't go any farther
}

void Map::lineAttack(Mobj* t1, Angle angle, Fixed distance, Fixed slope, int damage) {
    angle.m_value >>= ANGLETOFINESHIFT;
    m_shootThing = t1;
    m_laDamage = damage;
    Fixed x2 = t1->x + (distance >> FRACBITS) * m_game->m_fineCosine[angle];
    Fixed y2 = t1->y + (distance >> FRACBITS) * m_game->m_fineSine[angle];
    m_shootZ = t1->z + (t1->height >> 1) + 8 * FRACUNIT;
    if (m_game->isHexen()) {
        m_shootZ -= t1->floorclip;
    } else if (t1->flags2 & MF2_FEETARECLIPPED) {
        m_shootZ -= FOOTCLIPSIZE;
    }
    m_attackRange = distance;
    m_aimSlope = slope;

    if (pathTraverse(
            t1->x, t1->y, x2, y2, PT_ADDLINES | PT_ADDTHINGS, [&](Intercept& in) { return PTRShootTraverse(in); })) {
        // if (m_game->isHexen()) { TODO pufftype
        //     switch (PuffType) {
        //     case HEXEN_MT_PUNCHPUFF:
        //         S_StartMobjSound(t1, hexen_sfx_fighter_punch_miss);
        //         break;
        //     case HEXEN_MT_HAMMERPUFF:
        //     case HEXEN_MT_AXEPUFF:
        //     case HEXEN_MT_AXEPUFF_GLOW:
        //         S_StartMobjSound(t1, hexen_sfx_fighter_hammer_miss);
        //         break;
        //     case HEXEN_MT_FLAMEPUFF:
        //         P_SpawnPuff(x2, y2, shootz + FixedMul(slope, distance));
        //         break;
        //     default:
        //         break;
        //     }
        // }
    }
}

bool Map::PTRShootTraverse(Intercept& in) {
    Fixed x;
    Fixed y;
    Fixed z;
    Fixed frac;

    Mobj* th = nullptr;

    Fixed slope;
    Fixed dist;
    Fixed thingtopslope;
    Fixed thingbottomslope;

    if (in.m_isaline) {
        Linedef* li = in.m_d.line;

        if (li->special) m_game->m_mapFormat->shootSpecialLine(m_shootThing, li);

        if (m_game->m_mapFormat->zdoom && li->special == zl_line_horizon) return false;

        if (li->flags & ML_TWOSIDED &&
            !(li->flags & (ML_BLOCKEVERYTHING | ML_BLOCKHITSCAN))) { // crosses a two sided (really 2s) line
            lineOpening(*li, NULL);
            dist = Fixed::mul(m_attackRange, in.m_frac);

            // killough 11/98: simplify

            // e6y: emulation of missed back side on two-sided lines.
            // backsector can be NULL if overrun_missedbackside_emulate is 1
            if (!li->backsector) {
                if ((slope = Fixed::div(m_lineOpening.m_bottom - m_shootZ, dist)) <= m_aimSlope &&
                    (slope = Fixed::div(m_lineOpening.m_top - m_shootZ, dist)) >= m_aimSlope)
                    return true; // shot continues
            } else if ((li->frontsector->floorheight == li->backsector->floorheight ||
                        (slope = Fixed::div(m_lineOpening.m_bottom - m_shootZ, dist)) <= m_aimSlope) &&
                       (li->frontsector->ceilingheight == li->backsector->ceilingheight ||
                        (slope = Fixed::div(m_lineOpening.m_top - m_shootZ, dist)) >= m_aimSlope))
                return true; // shot continues
        }

        // hit line
        // position a bit closer

        if (settings::get("game.freeaim", false)) {
            int64_t real_z;
            int side = m_game->m_mapFormat->pointOnLineSide(m_trace.m_x, m_trace.m_y, *li);
            Sector* sec = side ? li->backsector : li->frontsector;

            real_z = (int64_t)m_shootZ + Fixed::mul64(m_aimSlope, Fixed::mul(in.m_frac, m_attackRange));
            z = real_z > INT_MAX ? INT_MAX : real_z < INT_MIN ? INT_MIN : real_z;

            if (sec && sec->floorheight > z) {
                Fixed dist;

                if (sec->floorpic.m_name == m_game->m_skyFlatName) return false;

                z = sec->floorheight;
                dist = Fixed::div(z - m_shootZ, m_aimSlope);
                frac = Fixed::div(dist, m_attackRange);
            } else if (sec && sec->ceilingheight < z) {
                Fixed dist;

                if (sec->ceilingpic.m_name == m_game->m_skyFlatName) return false;

                // puff spawn height is +/- (255 << 10)
                z = sec->ceilingheight - m_game->m_mobjInfo[MT_PUFF].m_height - (255 << 10);
                dist = Fixed::div(z - m_shootZ, m_aimSlope);
                frac = Fixed::div(dist, m_attackRange);
            } else {
                frac = in.m_frac - Fixed::div(4 * FRACUNIT, m_attackRange);
                z = m_shootZ + Fixed::mul(m_aimSlope, Fixed::mul(frac, m_attackRange));
            }
        } else {
            frac = in.m_frac - Fixed::div(4 * FRACUNIT, m_attackRange);
            z = m_shootZ + Fixed::mul(m_aimSlope, Fixed::mul(frac, m_attackRange));

            if (li->frontsector->ceilingpic.m_name == m_game->m_skyFlatName) {
                // don't shoot the sky!

                if (z > li->frontsector->ceilingheight) return false;

                // it's a sky hack wall

                if (li->backsector && li->backsector->ceilingpic.m_name == m_game->m_skyFlatName)

                    // fix bullet-eaters -- killough:
                    // WARNING: Almost all demos will lose sync without this
                    // demo_compatibility flag check!!! killough 1/18/98
                    if (m_game->hasDemoCompatibility() || li->backsector->ceilingheight < z) return false;
            }
        }

        x = m_trace.m_x + Fixed::mul(m_trace.m_dx, frac);
        y = m_trace.m_y + Fixed::mul(m_trace.m_dy, frac);

        // TODO damage linedef
        // if (li->health) {
        //     dsda_DamageLinedef(li, shootthing, la_damage);
        // }

        // Spawn bullet puffs.

        m_game->m_playManager.spawnPuff(x, y, z);

        // don't go any farther

        return false;
    }

    // shoot a thing

    th = in.m_d.thing;
    if (th == m_shootThing) return true; // can't shoot self

    if (!(th->flags & MF_SHOOTABLE)) return true; // corpse or something

    Player* shootthingPlayer = m_shootThing->player;

    if (m_game->isHeretic() && th->flags & MF_SHADOW && shootthingPlayer->readyweapon == wp_staff) return true;

    // check angles to see if the thing can be aimed at

    dist = Fixed::mul(m_attackRange, in.m_frac);
    thingtopslope = Fixed::div(th->z + th->height - m_shootZ, dist);

    if (thingtopslope < m_aimSlope) return true; // shot over the thing

    thingbottomslope = Fixed::div(th->z - m_shootZ, dist);

    if (thingbottomslope > m_aimSlope) return true; // shot under the thing

    // hit thing
    // position a bit closer

    frac = in.m_frac - Fixed::div(10 * FRACUNIT, m_attackRange);

    x = m_trace.m_x + Fixed::mul(m_trace.m_dx, frac);
    y = m_trace.m_y + Fixed::mul(m_trace.m_dy, frac);
    z = m_shootZ + Fixed::mul(m_aimSlope, Fixed::mul(frac, m_attackRange));

    // Spawn bullet puffs or blod spots,
    // depending on target type.
    // TODO heretic PuffType
    // if (heretic && PuffType == HERETIC_MT_BLASTERPUFF1) { // Make blaster big puff
    //     mobj_t* mo;
    //     mo = P_SpawnMobj(x, y, z, HERETIC_MT_BLASTERPUFF2);
    //     S_StartMobjSound(mo, heretic_sfx_blshit);
    // } else {
    if (m_game->isRaven() || in.m_d.thing->flags & MF_NOBLOOD)
        m_game->m_playManager.spawnPuff(x, y, z);
    else
        m_game->m_playManager.spawnBlood(x, y, z, m_laDamage, th);
    // }

    if (m_laDamage) {
        if (m_game->isRaven() && !(in.m_d.thing->flags & MF_NOBLOOD) && !(in.m_d.thing->flags2 & MF2_INVULNERABLE)) {
            // if (PuffType == HEXEN_MT_AXEPUFF || PuffType == HEXEN_MT_AXEPUFF_GLOW) {
            //     P_BloodSplatter2(x, y, z, in.d.thing);
            // }
            if (m_game->m_rng.random(pr_heretic) < 192) {
                m_game->m_playManager.bloodSplatter(x, y, z, in.m_d.thing);
            }
        }

        // if (hexen && PuffType == HEXEN_MT_FLAMEPUFF2) { // Cleric FlameStrike does fire damage
        //     extern mobj_t LavaInflictor;

        //     P_DamageMobj(th, &LavaInflictor, shootthing, m_laDamage);
        // } else {
        th->dealDamage(m_shootThing, m_shootThing, m_laDamage);
        // }
    }

    // don't go any farther
    return false;
}

void Map::rejectOverrun(uint32_t length, int totalLines) {
    const unsigned int required = (m_sectors.size() * m_sectors.size() + 7) / 8;

    if (length >= required) return;

    // Preserve original size before resizing.
    m_reject.resize(required);

    uint8_t pad = m_game->m_prboomComp[PC_REJECT_PAD_WITH_FF].state ? 0xFF : 0x00;

    std::fill(m_reject.begin() + length, m_reject.end(), pad);

    // if (!m_game->isHexen() && m_game->hasDemoCompatibility() && PROCESS(OVERFLOW_REJECT)) { TODO overflow
    //     ShowOverflowWarning(OVERFLOW_REJECT, (required - length > 16) || (length % 4 != 0), "");

    //     if (EMULATE(OVERFLOW_REJECT)) {
    //         uint32_t rejectPad[4] = {0, 0, 50, 0x1d4a11};

    //         rejectPad[0] = ((totalLines * 4 + 3) & ~3) + 24;

    //         uint8_t* dest = m_reject.data() + length;

    //         for (unsigned int i = 0; i < (required - length) && i < 16; ++i) {
    //             uint32_t value = rejectPad[i / 4];
    //             dest[i] = static_cast<uint8_t>((value >> ((i % 4) * 8)) & 0xFF);
    //         }
    //     }
    // }

    if (length) {
        spdlog::warn("REJECT too short ({}<{}) - padded\n", length, required);
    }
}

int Map::divlineSide(Fixed x, Fixed y, const Divline& node) {
    Fixed left, right;
    return !node.m_dx ? x == node.m_x ? 2
            : x <= node.m_x           ? node.m_dy > 0
                                      : node.m_dy < 0
        : !node.m_dy  ? (m_game->m_compLevel < prboom_4_compatibility ? x : y) == node.m_y ? 2
            : y <= node.m_y                                                               ? node.m_dx < 0
                                                                                          : node.m_dx > 0
        : (right = ((y - node.m_y) >> FRACBITS) * (node.m_dx >> FRACBITS)) <
            (left = ((x - node.m_x) >> FRACBITS) * (node.m_dy >> FRACBITS))
        ? 0
        : right == left ? 2
                        : 1;
}

int Map::divlineCrossed(Fixed x1, Fixed y1, Fixed x2, Fixed y2, Divline& node) {
    return (divlineSide(x1, y1, node) == divlineSide(x2, y2, node));
}

bool Map::crossSubsectorPrBoom(int num) {
    Ssline* ssline = &m_ssLines[m_sslineIndices[num]];
    const Ssline* ssline_last = &m_ssLines[m_sslineIndices[num + 1]];
    Fixed opentop = 0, openbottom = 0;
    const Sector *front = nullptr, *back = nullptr;

    // #ifdef RANGECHECK
    //     if (num >= numsubsectors)
    //         I_Error("P_CrossSubsector: ss %i with numss = %i", num, numsubsectors);
    // #endif

    // check lines
    for (; ssline < ssline_last; ssline++) {
        Divline divl;

        /* OPTIMIZE: killough 4/20/98: Added quick bounding-box rejection test
     * cph - this is causing demo desyncs on original Doom demos.
     *  Who knows why. Exclude test for those.
     */
        if (ssline->bbox[BOXLEFT] > m_los.bbox[BOXRIGHT] || ssline->bbox[BOXRIGHT] < m_los.bbox[BOXLEFT] ||
            ssline->bbox[BOXBOTTOM] > m_los.bbox[BOXTOP] || ssline->bbox[BOXTOP] < m_los.bbox[BOXBOTTOM]) {
            ssline->linedef->validcount = m_validCount;
            continue;
        }

        // Forget this line if it doesn't cross the line of sight
        if (divlineCrossed(ssline->x1, ssline->y1, ssline->x2, ssline->y2, m_los.strace)) {
            ssline->linedef->validcount = m_validCount;
            continue;
        }

        divl.m_dx = ssline->x2 - (divl.m_x = ssline->x1);
        divl.m_dy = ssline->y2 - (divl.m_y = ssline->y1);

        // line isn't crossed?
        if (divlineCrossed(m_los.strace.m_x, m_los.strace.m_y, m_los.t2x, m_los.t2y, divl)) {
            ssline->linedef->validcount = m_validCount;
            continue;
        }

        // allready checked other side?
        if (ssline->linedef->validcount == m_validCount) continue;

        ssline->linedef->validcount = m_validCount;

        // cph - do what we can before forced to check intersection
        if (ssline->linedef->flags & ML_TWOSIDED) {
            // crosses a two sided line
            front = ssline->seg->frontsector;
            back = ssline->seg->backsector;

            // no wall to block sight with?
            if (front->floorheight == back->floorheight && front->ceilingheight == back->ceilingheight) continue;

            // possible occluder
            // because of ceiling height differences
            opentop = std::min(front->ceilingheight, back->ceilingheight);

            // because of floor height differences
            openbottom = std::max(front->floorheight, back->floorheight);

            // cph - reject if does not intrude in the z-space of the possible m_los
            if ((opentop >= m_los.maxz) && (openbottom <= m_los.minz)) continue;
        }

        // cph - if bottom >= top or top < minz or bottom > maxz then it must be
        // solid wrt this m_los
        if (!(ssline->linedef->flags & ML_TWOSIDED) || (openbottom >= opentop) ||
            (m_game->m_prboomComp[PC_FORCE_LXDOOM_DEMO_COMPATIBILITY].state
                 ? (opentop <= m_los.minz) || (openbottom >= m_los.maxz)
                 : (opentop < m_los.minz) || (openbottom > m_los.maxz)))
            return false;

        { // crosses a two sided line
            /* cph 2006/07/15 - oops, we missed this in 2.4.0 & .1;
       *  use P_InterceptVector2 for those compat levels only. */
            Fixed frac =
                (m_game->m_compLevel == prboom_5_compatibility || m_game->m_compLevel == prboom_6_compatibility)
                ? interceptVector2(m_los.strace, divl)
                : interceptVector(m_los.strace, divl);

            if (front->floorheight != back->floorheight) {
                Fixed slope = Fixed::div(openbottom - m_los.sightzstart, frac);
                if (slope > m_los.bottomslope) m_los.bottomslope = slope;
            }

            if (front->ceilingheight != back->ceilingheight) {
                Fixed slope = Fixed::div(opentop - m_los.sightzstart, frac);
                if (slope < m_los.topslope) m_los.topslope = slope;
            }

            if (m_los.topslope <= m_los.bottomslope) return false; // stop
        }
    }
    // passed the subsector ok
    return true;
}

bool Map::crossSubsectorDoom(int num) {
    Ssline* ssline = &m_ssLines[m_sslineIndices[num]];
    const Ssline* ssline_last = &m_ssLines[m_sslineIndices[num + 1]];

    // #ifdef RANGECHECK
    //     if (num >= numsubsectors)
    //         I_Error("P_CrossSubsector: ss %i with numss = %i", num, numsubsectors);
    // #endif

    for (; ssline < ssline_last; ssline++) {
        Divline divl;
        Fixed opentop, openbottom;
        const Sector *front, *back;
        Fixed frac;

        // line isn't crossed?
        if (divlineCrossed(ssline->x1, ssline->y1, ssline->x2, ssline->y2, m_los.strace)) {
            ssline->linedef->validcount = m_validCount;
            continue;
        }

        divl.m_dx = ssline->x2 - (divl.m_x = ssline->x1);
        divl.m_dy = ssline->y2 - (divl.m_y = ssline->y1);

        // line isn't crossed?
        if (divlineCrossed(m_los.strace.m_x, m_los.strace.m_y, m_los.t2x, m_los.t2y, divl)) {
            ssline->linedef->validcount = m_validCount;
            continue;
        }

        // allready checked other side?
        if (ssline->linedef->validcount == m_validCount) continue;

        ssline->linedef->validcount = m_validCount;

        // stop because it is not two sided anyway
        if (!(ssline->linedef->flags & ML_TWOSIDED)) return false;

        // crosses a two sided line
        front = ssline->seg->frontsector;
        back = ssline->seg->backsector;

        // missed back side on two-sided lines.
        if (!back) {
            back = getSectorAtNullAddress();
        }

        // no wall to block sight with?
        if (front->floorheight == back->floorheight && front->ceilingheight == back->ceilingheight) continue;

        // possible occluder
        // because of ceiling height differences
        opentop = std::min(front->ceilingheight, back->ceilingheight);

        // because of floor height differences
        openbottom = std::max(front->floorheight, back->floorheight);

        // quick test for totally closed doors
        if (openbottom >= opentop) return false; // stop

        frac = interceptVector2(m_los.strace, divl);

        if (front->floorheight != back->floorheight) {
            Fixed slope = Fixed::div(openbottom - m_los.sightzstart, frac);
            if (slope > m_los.bottomslope) m_los.bottomslope = slope;
        }

        if (front->ceilingheight != back->ceilingheight) {
            Fixed slope = Fixed::div(opentop - m_los.sightzstart, frac);
            if (slope < m_los.topslope) m_los.topslope = slope;
        }

        if (m_los.topslope <= m_los.bottomslope) return false; // stop
    }
    // passed the subsector ok
    return true;
}

bool Map::crossSubsectorBoom(int num) {
    const size_t beg = m_sslineIndices[num];
    const size_t last = m_sslineIndices[num + 1];

    // #ifdef RANGECHECK
    //     if (num >= numsubsectors)
    //         I_Error("P_CrossSubsector: ss %i with numss = %i", num, numsubsectors);
    // #endif

    for (size_t i = beg; i < last; i++) {
        Ssline* ssline = &m_ssLines[i];
        Divline divl;
        Fixed opentop, openbottom;
        const Sector *front, *back;
        Fixed frac;

        // OPTIMIZE: killough 4/20/98: Added quick bounding-box rejection test

        if (ssline->bbox[BOXLEFT] > m_los.bbox[BOXRIGHT] || ssline->bbox[BOXRIGHT] < m_los.bbox[BOXLEFT] ||
            ssline->bbox[BOXBOTTOM] > m_los.bbox[BOXTOP] || ssline->bbox[BOXTOP] < m_los.bbox[BOXBOTTOM]) {
            ssline->linedef->validcount = m_validCount;
            continue;
        }

        // line isn't crossed?
        if (divlineCrossed(ssline->x1, ssline->y1, ssline->x2, ssline->y2, m_los.strace)) {
            ssline->linedef->validcount = m_validCount;
            continue;
        }

        divl.m_dx = ssline->x2 - (divl.m_x = ssline->x1);
        divl.m_dy = ssline->y2 - (divl.m_y = ssline->y1);

        // line isn't crossed?
        if (divlineCrossed(m_los.strace.m_x, m_los.strace.m_y, m_los.t2x, m_los.t2y, divl)) {
            ssline->linedef->validcount = m_validCount;
            continue;
        }

        // allready checked other side?
        if (ssline->linedef->validcount == m_validCount) continue;

        ssline->linedef->validcount = m_validCount;

        // stop because it is not two sided anyway
        if (!(ssline->linedef->flags & ML_TWOSIDED) || ssline->linedef->flags & (ML_BLOCKEVERYTHING | ML_BLOCKSIGHT))
            return false;

        // crosses a two sided line
        front = ssline->seg->frontsector;
        back = ssline->seg->backsector;

        // no wall to block sight with?
        if (front->floorheight == back->floorheight && front->ceilingheight == back->ceilingheight) continue;

        // possible occluder
        // because of ceiling height differences
        opentop = std::min(front->ceilingheight, back->ceilingheight);

        // because of floor height differences
        openbottom = std::max(front->floorheight, back->floorheight);

        // quick test for totally cm_losed doors
        if (openbottom >= opentop) return false; // stop

        frac = interceptVector2(m_los.strace, divl);

        if (front->floorheight != back->floorheight) {
            Fixed slope = Fixed::div(openbottom - m_los.sightzstart, frac);
            if (slope > m_los.bottomslope) m_los.bottomslope = slope;
        }

        if (front->ceilingheight != back->ceilingheight) {
            Fixed slope = Fixed::div(opentop - m_los.sightzstart, frac);
            if (slope < m_los.topslope) m_los.topslope = slope;
        }

        if (m_los.topslope <= m_los.bottomslope) return false; // stop
    }

    if (!crossSubsectorPoly(num)) return false;

    // passed the subsector ok
    return true;
}

bool Map::crossSubsectorPoly(int num) {
    if (m_game->m_mapFormat->zdoom && m_subsectors[num].poly) {
        int polyCount;
        Seg** polySeg;

        polyCount = m_subsectors[num].poly->numsegs;
        polySeg = m_subsectors[num].poly->segs;

        while (polyCount--) {
            Divline divl;
            Linedef* line;

            line = (*polySeg++)->linedef;
            if (line->validcount == m_validCount) continue;

            // OPTIMIZE: killough 4/20/98: Added quick bounding-box rejection test

            if (line->m_bbox[BOXLEFT] > m_los.bbox[BOXRIGHT] || line->m_bbox[BOXRIGHT] < m_los.bbox[BOXLEFT] ||
                line->m_bbox[BOXBOTTOM] > m_los.bbox[BOXTOP] || line->m_bbox[BOXTOP] < m_los.bbox[BOXBOTTOM]) {
                line->validcount = m_validCount;
                continue;
            }

            // line isn't crossed?
            if (divlineCrossed(line->v1->m_x, line->v1->m_y, line->v2->m_x, line->v2->m_y, m_los.strace)) {
                line->validcount = m_validCount;
                continue;
            }

            divl.m_dx = line->v2->m_x - (divl.m_x = line->v1->m_x);
            divl.m_dy = line->v2->m_y - (divl.m_y = line->v1->m_y);

            // line isn't crossed?
            if (divlineCrossed(m_los.strace.m_x, m_los.strace.m_y, m_los.t2x, m_los.t2y, divl)) {
                line->validcount = m_validCount;
                continue;
            }

            // already checked other side?
            if (line->validcount == m_validCount) continue;

            line->validcount = m_validCount;

            // stop because it is not two sided anyway
            return false;
        }
    }

    return true;
}

bool Map::crossBSPNodePrBoom(int bspnum) {
    while (!(bspnum & NF_SUBSECTOR)) {
        const Node* bsp = &m_nodes[bspnum];
        int side, side2;
        side = divlineSide(m_los.strace.m_x, m_los.strace.m_y, *(const Divline*)bsp) & 1;
        side2 = divlineSide(m_los.t2x, m_los.t2y, *(const Divline*)bsp);
        if (side == side2)
            bspnum = bsp->children[side]; // doesn't touch the other side
        else // the partition plane is crossed here
            if (!crossBSPNodePrBoom(bsp->children[side]))
                return 0; // cross the starting side
            else
                bspnum = bsp->children[side ^ 1]; // cross the ending side
    }
    return m_game->m_crossSubsectorFunc(bspnum == -1 ? 0 : bspnum & ~NF_SUBSECTOR);
}

bool Map::crossBSPNodeLxDoom(int bspnum) {
    while (!(bspnum & NF_SUBSECTOR)) {
        const Node* bsp = &m_nodes[bspnum];
        int side, side2;
        side = m_game->m_mapFormat->pointOnSide(m_los.strace.m_x, m_los.strace.m_y, *bsp);
        side2 = m_game->m_mapFormat->pointOnSide(m_los.t2x, m_los.t2y, *bsp);
        if (side == side2)
            bspnum = bsp->children[side]; // doesn't touch the other side
        else // the partition plane is crossed here
            if (!crossBSPNodeLxDoom(bsp->children[side]))
                return 0; // cross the starting side
            else
                bspnum = bsp->children[side ^ 1]; // cross the ending side
    }
    return m_game->m_crossSubsectorFunc(bspnum == -1 ? 0 : bspnum & ~NF_SUBSECTOR);
}

bool Map::crossBSPNode(int bspnum) {
    /* cph - LxDoom used some R_* funcs here */
    if (m_game->m_compLevel == lxdoom_1_compatibility || m_game->m_prboomComp[PC_FORCE_LXDOOM_DEMO_COMPATIBILITY].state)
        return crossBSPNodeLxDoom(bspnum);
    else
        return crossBSPNodePrBoom(bspnum);
}

bool Map::checkSight(Mobj* t1, Mobj* t2) {
    if (m_game->m_compLevel == doom_12_compatibility) {
        // return P_CheckSight_12(t1, t2);
    }

    Sector* s1 = t1->subsector->sector;
    Sector* s2 = t2->subsector->sector;
    int pnum = (s1->m_sectorIndex) * m_sectors.size() + (s2->m_sectorIndex);

    // First check for trivial rejection.
    // Determine subsector entries in REJECT table.
    //
    // Check in REJECT table.

    if (m_reject[pnum >> 3] & (1 << (pnum & 7))) // can't possibly be connected
        return false;

    // killough 4/19/98: make fake floors and ceilings block monster view

    if ((s1->heightsec != -1 &&
         ((t1->z + t1->height <= m_sectors[s1->heightsec].floorheight &&
           t2->z >= m_sectors[s1->heightsec].floorheight) ||
          (t1->z >= m_sectors[s1->heightsec].ceilingheight &&
           t2->z + t1->height <= m_sectors[s1->heightsec].ceilingheight))) ||
        (s2->heightsec != -1 &&
         ((t2->z + t2->height <= m_sectors[s2->heightsec].floorheight &&
           t1->z >= m_sectors[s2->heightsec].floorheight) ||
          (t2->z >= m_sectors[s2->heightsec].ceilingheight &&
           t1->z + t2->height <= m_sectors[s2->heightsec].ceilingheight))))
        return false;

    /* killough 11/98: shortcut for melee situations
   * same subsector? obviously visible
   * cph - compatibility optioned for demo sync, cf HR06-UV.LMP */
    if ((t1->subsector == t2->subsector) && (m_game->m_compLevel >= mbf_compatibility)) return true;

    // An unobstructed LOS is possible.
    // Now look from eyes of t1 to any part of t2.

    m_validCount++;

    m_los.topslope =
        (m_los.bottomslope = t2->z - (m_los.sightzstart = t1->z + t1->height - (t1->height >> 2))) + t2->height;
    m_los.strace.m_dx = (m_los.t2x = t2->x) - (m_los.strace.m_x = t1->x);
    m_los.strace.m_dy = (m_los.t2y = t2->y) - (m_los.strace.m_y = t1->y);

    if (t1->x > t2->x)
        m_los.bbox[BOXRIGHT] = t1->x, m_los.bbox[BOXLEFT] = t2->x;
    else
        m_los.bbox[BOXRIGHT] = t2->x, m_los.bbox[BOXLEFT] = t1->x;

    if (t1->y > t2->y)
        m_los.bbox[BOXTOP] = t1->y, m_los.bbox[BOXBOTTOM] = t2->y;
    else
        m_los.bbox[BOXTOP] = t2->y, m_los.bbox[BOXBOTTOM] = t1->y;

    /* cph - calculate min and max z of the potential line of sight
   * For old demos, we disable this optimisation by setting them to
   * the extremes */
    if (m_game->m_compLevel == lxdoom_1_compatibility ||
        m_game->m_prboomComp[PC_FORCE_LXDOOM_DEMO_COMPATIBILITY].state) {
        if (m_los.sightzstart < t2->z) {
            m_los.maxz = t2->z + t2->height;
            m_los.minz = m_los.sightzstart;
        } else if (m_los.sightzstart > t2->z + t2->height) {
            m_los.maxz = m_los.sightzstart;
            m_los.minz = t2->z;
        } else {
            m_los.maxz = t2->z + t2->height;
            m_los.minz = t2->z;
        }
    } else {
        m_los.maxz = INT_MAX;
        m_los.minz = INT_MIN;
    }

    // the head node is the last node output
    return crossBSPNode(m_nodes.size() - 1);
}

bool Map::sightBlockLinesIterator(int x, int y) {
    size_t idx = y * m_blockmap.m_columns + x;

    // Invalid block, ignore this one
    if (idx < 0) return true;

    auto& list = m_blockmap.m_blocklist.at(idx);

    // if (m_game->m_mapFormat->polyobjs) { TODO polyobjects
    //     PolyBlock* polyLink;
    //     Seg** segList;
    //     int i;
    //     extern polyblock_t** PolyBlockMap;

    //     polyLink = PolyBlockMap[offset];
    //     while (polyLink) {
    //         if (polyLink->polyobj) { // only check non-empty links
    //             if (polyLink->polyobj->validcount != validcount) {
    //                 segList = polyLink->polyobj->segs;

    //                 for (i = 0; i < polyLink->polyobj->numsegs; i++, segList++)
    //                     if (!P_SightCheckLine((*segList)->linedef))
    //                         return false;

    //                 polyLink->polyobj->validcount = validcount;
    //             }
    //         }
    //         polyLink = polyLink->next;
    //     }
    // }

    for (int line : list) {
        if (!sightCheckLine(m_linedefs[line])) return false;
    }

    return true; // everything was checked
}

bool Map::sightCheckLine(Linedef& ld) {
    if (ld.validcount == m_validCount) return true; // line has already been checked

    ld.validcount = m_validCount;

    int s1 = m_game->m_mapFormat->pointOnDivlineSide(ld.v1->m_x, ld.v1->m_y, m_trace);
    int s2 = m_game->m_mapFormat->pointOnDivlineSide(ld.v2->m_x, ld.v2->m_y, m_trace);
    if (s1 == s2) return true; // line isn't crossed

    Divline dl(ld);

    s1 = m_game->m_mapFormat->pointOnDivlineSide(m_trace.m_x, m_trace.m_y, dl);
    s2 = m_game->m_mapFormat->pointOnDivlineSide(m_trace.m_x + m_trace.m_dx, m_trace.m_y + m_trace.m_dy, dl);
    if (s1 == s2) return true; // line isn't crossed

    if (!ld.backsector) return false; // stop checking

    // store the line for later intersection testing
    // intercept_p->d.line = ld;
    // intercept_p++;
    Intercept intercept;
    intercept.m_d.line = &ld;

    m_intercepts.push_back(intercept);

    return true;
}

bool Map::PTRSightTraverse(Intercept& in) {
    Fixed slope;

    Linedef* li = in.m_d.line;

    //
    // crosses a two sided line
    //
    lineOpening(*li, nullptr);

    if (m_lineOpening.m_bottom >= m_lineOpening.m_top) // quick test for totally closed doors
        return false; // stop

    if (li->frontsector->floorheight != li->backsector->floorheight) {
        slope = Fixed::div(m_lineOpening.m_bottom - m_sightZStart, in.m_frac);
        if (slope > m_bottomSlope) m_bottomSlope = slope;
    }

    if (li->frontsector->ceilingheight != li->backsector->ceilingheight) {
        slope = Fixed::div(m_lineOpening.m_top - m_sightZStart, in.m_frac);
        if (slope < m_topSlope) m_topSlope = slope;
    }

    if (m_topSlope <= m_bottomSlope) return false; // stop

    return true; // keep going
}

bool Map::sightTraverseIntercepts() {
    Fixed dist;

    size_t count = m_intercepts.size();
    //
    // calculate intercept distance
    //
    // for (scan = intercepts; scan < intercept_p; scan++) {
    for (auto& scan : m_intercepts) {
        Divline dl(*scan.m_d.line);
        scan.m_frac = interceptVector(m_trace, dl);
    }

    //
    // go through in order
    //
    Intercept* in = nullptr; // shut up compiler warning

    while (count--) {
        dist = INT_MAX;
        for (auto& scan : m_intercepts) {
            if (scan.m_frac < dist) {
                dist = scan.m_frac;
                in = &scan;
            }
        }

        if (!PTRSightTraverse(*in)) return false; // don't bother going farther
        in->m_frac = INT_MAX;
    }

    return true; // everything was traversed
}

bool Map::sightPathTraverse(Fixed x1, Fixed y1, Fixed x2, Fixed y2) {
    Fixed xt1, yt1, xt2, yt2;
    Fixed xstep, ystep;
    Fixed partial;
    Fixed xintercept, yintercept;
    int mapx, mapy, mapxstep, mapystep;
    int count;

    m_validCount++;
    // intercept_p = intercepts;
    m_intercepts.clear();

    if (((x1 - m_blockmap.m_xOrigin) & (MAPBLOCKSIZE - 1)) == 0) x1 += FRACUNIT; // don't side exactly on a line
    if (((y1 - m_blockmap.m_yOrigin) & (MAPBLOCKSIZE - 1)) == 0) y1 += FRACUNIT; // don't side exactly on a line
    m_trace.m_x = x1;
    m_trace.m_y = y1;
    m_trace.m_dx = x2 - x1;
    m_trace.m_dy = y2 - y1;

    x1 -= m_blockmap.m_xOrigin;
    y1 -= m_blockmap.m_yOrigin;
    xt1 = getSafeBlockX(x1);
    yt1 = getSafeBlockY(y1);

    x2 -= m_blockmap.m_xOrigin;
    y2 -= m_blockmap.m_yOrigin;
    xt2 = getSafeBlockX(x2);
    yt2 = getSafeBlockY(y2);

    // points should never be out of bounds, but check once instead of
    // each block
    if (xt1 < 0 || yt1 < 0 || xt1 >= m_blockmap.m_columns || yt1 >= m_blockmap.m_rows || xt2 < 0 || yt2 < 0 ||
        xt2 >= m_blockmap.m_columns || yt2 >= m_blockmap.m_rows)
        return false;

    if (xt2 > xt1) {
        mapxstep = 1;
        partial = FRACUNIT - ((x1 >> MAPBTOFRAC) & (FRACUNIT - 1));
        ystep = Fixed::div(y2 - y1, abs(x2 - x1));
    } else if (xt2 < xt1) {
        mapxstep = -1;
        partial = (x1 >> MAPBTOFRAC) & (FRACUNIT - 1);
        ystep = Fixed::div(y2 - y1, abs(x2 - x1));
    } else {
        mapxstep = 0;
        partial = FRACUNIT;
        ystep = 256 * FRACUNIT;
    }
    yintercept = (y1 >> MAPBTOFRAC) + Fixed::mul(partial, ystep);

    if (yt2 > yt1) {
        mapystep = 1;
        partial = FRACUNIT - ((y1 >> MAPBTOFRAC) & (FRACUNIT - 1));
        xstep = Fixed::div(x2 - x1, abs(y2 - y1));
    } else if (yt2 < yt1) {
        mapystep = -1;
        partial = (y1 >> MAPBTOFRAC) & (FRACUNIT - 1);
        xstep = Fixed::div(x2 - x1, abs(y2 - y1));
    } else {
        mapystep = 0;
        partial = FRACUNIT;
        xstep = 256 * FRACUNIT;
    }
    xintercept = (x1 >> MAPBTOFRAC) + Fixed::mul(partial, xstep);

    //
    // step through map blocks
    // Count is present to prevent a round off error from skipping the break
    mapx = xt1;
    mapy = yt1;

    for (count = 0; count < 64; count++) {
        if (!sightBlockLinesIterator(mapx, mapy)) {
            m_sightcounts[1]++;
            return false; // early out
        }

        if (mapx == xt2 && mapy == yt2) break;

        if ((yintercept >> FRACBITS) == mapy) {
            yintercept += ystep;
            mapx += mapxstep;
        } else if ((xintercept >> FRACBITS) == mapx) {
            xintercept += xstep;
            mapy += mapystep;
        }
    }

    //
    // couldn't early out, so go through the sorted list
    //
    m_sightcounts[2]++;

    return sightTraverseIntercepts();
}

bool Map::checkSight12(Mobj* t1, Mobj* t2) {
    //
    // check for trivial rejection
    //
    int s1 = (t1->subsector->sector->m_sectorIndex);
    int s2 = (t2->subsector->sector->m_sectorIndex);
    int pnum = s1 * m_sectors.size() + s2;
    int bytenum = pnum >> 3;
    int bitnum = 1 << (pnum & 7);

    if (m_reject[bytenum] & bitnum) {
        m_sightcounts[0]++;
        return false; // can't possibly be connected
    }

    //
    // check precisely
    //
    m_sightZStart = t1->z + t1->height - (t1->height >> 2);
    m_topSlope = (t2->z + t2->height) - m_sightZStart;
    m_bottomSlope = (t2->z) - m_sightZStart;

    return sightPathTraverse(t1->x, t1->y, t2->x, t2->y);
}

bool Map::ITStompThing(Mobj* thing) {
    Fixed blockdist;

    // phares 9/10/98: moved this self-check to start of routine

    // don't clip against self

    if (thing == m_tmThing) return true;

    if (!(thing->flags & MF_SHOOTABLE)) // Can't shoot it? Can't stomp it!
        return true;

    blockdist = thing->radius + m_tmThing->radius;

    if (std::abs(thing->x - m_tmX) >= blockdist || std::abs(thing->y - m_tmY) >= blockdist)
        return true; // didn't hit it

    // monsters don't stomp things except on boss level
    // killough 8/9/98: make consistent across all levels
    if (!m_telefrag && !(m_game->m_mapInfoManager.flags & MI_ALLOW_MONSTER_TELEFRAGS) &&
        !(m_tmThing->flags2 & MF2_TELESTOMP))
        return false;

    thing->dealDamage(m_tmThing, m_tmThing, 10000); // Stomp!

    return true;
}

bool Map::teleportMove(Mobj* thing, Fixed x, Fixed y, bool boss) {
    int xl;
    int xh;
    int yl;
    int yh;
    int bx;
    int by;

    Player* thingPlayer = thing->player;

    /* killough 8/9/98: make telefragging more consistent, preserve compatibility */
    m_telefrag = !m_game->isRaven() && (thingPlayer || (!m_game->m_comp[comp_telefrag] ? boss : m_mapNum == 30));

    // kill anything occupying the position

    m_tmThing = thing;
    m_tmFlags = thing->flags;

    m_tmX = x;
    m_tmY = y;

    m_tmBbox.m_box[BOXTOP] = y + m_tmThing->radius;
    m_tmBbox.m_box[BOXBOTTOM] = y - m_tmThing->radius;
    m_tmBbox.m_box[BOXRIGHT] = x + m_tmThing->radius;
    m_tmBbox.m_box[BOXLEFT] = x - m_tmThing->radius;

    Sector* newsec = m_game->pointInSector(x, y);
    m_ceilingLine = nullptr;

    // The base floor/ceiling is from the sector
    // that contains the point.
    // Any contacted lines the step closer together
    // will adjust them.

    m_tmFloorZ = m_tmDropoffZ = newsec->floorheight;
    m_tmCeilingZ = newsec->ceilingheight;
    m_tmFloorpic = newsec->floorpic;

    m_validCount++;
    // numspechit = 0;
    m_specHits.clear();

    // stomp on any things contacted

    xl = getSafeBlockX(m_tmBbox.m_box[BOXLEFT] - m_blockmap.m_xOrigin - MAXRADIUS);
    xh = getSafeBlockX(m_tmBbox.m_box[BOXRIGHT] - m_blockmap.m_xOrigin + MAXRADIUS);
    yl = getSafeBlockY(m_tmBbox.m_box[BOXBOTTOM] - m_blockmap.m_yOrigin - MAXRADIUS);
    yh = getSafeBlockY(m_tmBbox.m_box[BOXTOP] - m_blockmap.m_yOrigin + MAXRADIUS);

    for (bx = xl; bx <= xh; bx++) {
        for (by = yl; by <= yh; by++) {
            if (!blockThingsIterator(bx, by, [&](Mobj* mo) { return ITStompThing(mo); })) return false;
        }
    }

    // the move is ok,
    // so unlink from the old position & link into the new position

    thing->unlinkFromPosition();

    thing->floorz = m_tmFloorZ;
    thing->ceilingz = m_tmCeilingZ;
    thing->dropoffz = m_tmDropoffZ; // killough 11/98

    thing->x = x;
    thing->y = y;

    thing->linkFromPosition();

    thing->PrevX = x;
    thing->PrevY = y;
    thing->PrevZ = thing->floorz;

    return true;
}

void Map::spawnVanillaExtras() {
    // allow MBF sky transfers in all complevels
    if (!m_game->isHeretic()) {
        for (size_t i = 0; i < m_linedefs.size(); ++i) {
            switch (m_linedefs[i].special) {
                const int* id_p;

            case 271: // Regular sky
            case 272: // Same, only flipped
                for (Sector* sec : getSectorsForTag(m_linedefs[i].special_args[0])) {
                    sec->floorsky = i | PL_SKYFLAT_LINE;
                    sec->ceilingsky = i | PL_SKYFLAT_LINE;
                }
                break;
            }
        }
    }
}

void Map::mapStart() {
    if (m_tmThing) utils::abort("Map::mapStart: m_tmThing is not null!");
}

short Map::getFloorLightLevel(Sector* sec) {
    return sec->lightlevel_floor +
        ((sec->flags & SECF_LIGHTFLOORABSOLUTE)
             ? 0
             : (sec->floorlightsec == -1 ? sec->lightlevel : m_sectors[sec->floorlightsec].lightlevel));
}

short Map::getCeilingLightLevel(Sector* sec) {
    return sec->lightlevel_ceiling +
        ((sec->flags & SECF_LIGHTCEILINGABSOLUTE)
             ? 0
             : (sec->ceilinglightsec == -1 ? sec->lightlevel : m_sectors[sec->ceilinglightsec].lightlevel));
}

bool Map::ITFindTarget(Mobj* mo) {
    Mobj* actor = m_currentActor;

    if (!((mo->flags ^ actor->flags) & MF_FRIEND && // Invalid target
          mo->health > 0 && (mo->flags & MF_COUNTKILL || mo->type == MT_SKULL)))
        return true;

    // If the monster is already engaged in a one-on-one attack
    // with a healthy friend, don't attack around 60% the time
    {
        const Mobj* targ = mo->target.get();
        if (targ && targ->target.get() == mo && m_game->m_rng.random(pr_skiptarget) > 100 &&
            (targ->flags ^ mo->flags) & MF_FRIEND && targ->health * 2 >= targ->getSpawnHealth())
            return true;
    }

    if (!actor->isVisible(mo, m_currentAllAround)) return true;

    actor->lastenemy = actor->target; // Remember previous target
    actor->target = Mobj::ref(mo); // Found target

    // Move the selected monster to the end of its associated
    // list, so that it gets searched last next time.

    {
        auto& container = m_game->m_playManager.m_thinkers[mo->flags & MF_FRIEND ? th_friends : th_enemies];
        auto it = std::find(container.begin(), container.end(), mo->shared_from_this());
        if (it != container.end()) container.erase(it);
        container.push_back(mo->shared_from_this());
    }

    return false;
}

bool Map::ITAvoidDropoff(Linedef& line) {
    if (line.backsector && // Ignore one-sided linedefs
        m_tmBbox.m_box[BOXRIGHT] > line.m_bbox.m_box[BOXLEFT] &&
        m_tmBbox.m_box[BOXLEFT] < line.m_bbox.m_box[BOXRIGHT] &&
        m_tmBbox.m_box[BOXTOP] > line.m_bbox.m_box[BOXBOTTOM] && // Linedef must be contacted
        m_tmBbox.m_box[BOXBOTTOM] < line.m_bbox.m_box[BOXTOP] &&
        m_game->m_mapFormat->boxOnLineSide(m_tmBbox, line) == -1) {
        Fixed front = line.frontsector->floorheight;
        Fixed back = line.backsector->floorheight;
        Angle angle;

        // The monster must contact one of the two floors,
        // and the other must be a tall dropoff (more than 24).

        if (back == m_floorZ && front < m_floorZ - FRACUNIT * 24)
            angle = m_game->pointToAngle2(0, 0, line.dx, line.dy); // front side dropoff
        else if (front == m_floorZ && back < m_floorZ - FRACUNIT * 24)
            angle = m_game->pointToAngle2(line.dx, line.dy, 0, 0); // back side dropoff
        else
            return true;

        // Move away from dropoff at a standard speed.
        // Multiple contacted linedefs are cumulative (e.g. hanging over corner)
        m_dropoffDeltaX -= m_game->m_fineSine[angle >> ANGLETOFINESHIFT] * 32;
        m_dropoffDeltaY += m_game->m_fineCosine[angle >> ANGLETOFINESHIFT] * 32;
    }
    return true;
}

int Map::splashDamage(Fixed dist) {
    int damage;

    // [XA] independent damage/distance calculation.
    //      same formula as eternity; thanks Quas :P
    if (!m_game->isHexen() && m_bomb.damage == m_bomb.distance)
        damage = m_bomb.damage - dist;
    else
        damage = (m_bomb.damage * (m_bomb.distance - dist) / m_bomb.distance) + 1;

    return damage;
}

bool Map::ITRadiusAttack(Mobj* thing) {
    Fixed dx;
    Fixed dy;
    Fixed dist;
    int damage;

    /* killough 8/20/98: allow bouncers to take damage
   * (missile bouncers are already excluded with MF_NOBLOCKMAP)
   */

    if (!(thing->flags & (MF_SHOOTABLE | MF_BOUNCES))) return true;

    if (thing->isSplashImmune(m_bomb.spot)) return true;

    if (m_game->isHexen()) {
        if (!(m_bomb.flags & BF_DAMAGESOURCE) && thing == m_bomb.source) { // don't damage the source of the explosion
            return true;
        }
        if (std::abs((thing->z - m_bomb.spot->z) >> FRACBITS) > 2 * m_bomb.distance) { // too high/low
            return true;
        }
    } else {
        // Boss spider and cyborg
        // take no damage from concussion.

        // killough 8/10/98: allow grenades to hurt anyone, unless
        // fired by Cyberdemons, in which case it won't hurt Cybers.

        if (m_bomb.spot->flags & MF_BOUNCES
                ? thing->type == MT_CYBORG && m_bomb.source->type == MT_CYBORG
                : thing->flags2 & (MF2_NORADIUSDMG | MF2_BOSS) && !(m_bomb.spot->flags2 & MF2_FORCERADIUSDMG))
            return true;
    }

    dx = std::abs(thing->x - m_bomb.spot->x);
    dy = std::abs(thing->y - m_bomb.spot->y);

    dist = dx > dy ? dx : dy;

    if (m_game->m_mapInfoManager.flags & MI_EXPLODE_IN_3D &&
        (m_bomb.spot->z < thing->z || m_bomb.spot->z >= thing->z + thing->height)) {
        Fixed dz;

        if (m_bomb.spot->z > thing->z) {
            dz = m_bomb.spot->z - thing->z - thing->height;
        } else {
            dz = thing->z - m_bomb.spot->z;
        }

        if (dist <= thing->radius) {
            dist = dz;
        } else {
            dist -= thing->radius;
            dist = approxDistance(dist, dz);
        }
    } else {
        dist -= thing->radius;

        if (dist < 0) dist = 0;
    }

    dist.m_value >>= FRACBITS;

    if (dist >= m_bomb.distance) return true; // out of range

    if (checkSight(thing, m_bomb.spot)) {
        // must be in direct path

        damage = splashDamage(dist);

        if (m_game->isHexen() && thing->player) {
            damage >>= 2;
        }

        thing->dealDamage(m_bomb.spot, m_bomb.source, damage);

        if (m_game->m_mapInfoManager.flags & MI_VERTICAL_EXPLOSION_THRUST && !(m_bomb.flags & BF_HORIZONTAL)) {
            Fixed thrust;
            Fixed dxy, dz;
            Angle an;

            dxy = approxDistance(dx, dy);
            dz = thing->z + thing->height / 2 - m_bomb.spot->z;
            an = m_game->pointToAngle2(0, 0, dxy, dz);

            thrust = damage * (FRACUNIT >> 3) * m_game->m_thrustFactor / thing->info->m_mass;

            thing->momz += Fixed::mul(thrust, m_game->m_fineSine[an >> ANGLETOFINESHIFT]);
        }
    }

    return true;
}

void Map::radiusAttack(Mobj* spot, Mobj* source, int damage, int distance, int flags) {
    Fixed dist = (distance + MAXRADIUS) << FRACBITS;
    int yh = getSafeBlockY(spot->y + dist - m_blockmap.m_yOrigin);
    int yl = getSafeBlockY(spot->y - dist - m_blockmap.m_yOrigin);
    int xh = getSafeBlockX(spot->x + dist - m_blockmap.m_xOrigin);
    int xl = getSafeBlockX(spot->x - dist - m_blockmap.m_xOrigin);

    m_bomb.spot = spot;
    if (m_game->isHeretic() && spot->type == HERETIC_MT_POD && spot->target) {
        m_bomb.source = spot->target.get();
    } else {
        m_bomb.source = source;
    }
    m_bomb.damage = damage;
    m_bomb.distance = distance;
    m_bomb.flags = flags;

    for (int y = yl; y <= yh; y++)
        for (int x = xl; x <= xh; x++) blockThingsIterator(x, y, [&](Mobj* mobj) { return ITRadiusAttack(mobj); });

    if (m_game->m_mapFormat->zdoom) {
        // dsda_RadiusAttackDestructibles(xl, xh, yl, yh); TODO ?
    }
}

bool Map::ITVileCheck(Mobj* thing) {
    int maxdist;
    bool check;

    if (!(thing->flags & MF_CORPSE)) return true; // not a monster

    if (thing->tics != -1) return true; // not lying still yet

    if (thing->info->m_raisestate == m_game->m_nullState) return true; // monster doesn't have a raise state

    maxdist = thing->info->m_radius + m_vileTryRadius;

    if (std::abs(thing->x - m_vileTryX) > maxdist || std::abs(thing->y - m_vileTryY) > maxdist)
        return true; // not actually touching

    // Check to see if the radius and height are zero. If they are      // phares
    // then this is a crushed monster that has been turned into a       //   |
    // gib. One of the options may be to ignore this guy.               //   V

    // Option 1: the original, buggy method, -> ghost (compatibility)
    // Option 2: ressurect the monster, but not as a ghost
    // Option 3: ignore the gib

    //    if (Option3)                                                  //   ^
    //        if ((thing->height == 0) && (thing->radius == 0))         //   |
    //            return true;                                          // phares

    m_corpseHit = thing;
    m_corpseHit->momx = m_corpseHit->momy = 0;
    if (m_game->m_comp[comp_vile]) // phares
    { //   |
        m_corpseHit->height.m_value <<= 2; //   V
        check = checkPosition(m_corpseHit, m_corpseHit->x, m_corpseHit->y);
        m_corpseHit->height.m_value >>= 2;
    } else {
        int height, radius;

        height = m_corpseHit->height; // save temporarily
        radius = m_corpseHit->radius; // save temporarily
        m_corpseHit->height = m_corpseHit->info->m_height;
        m_corpseHit->radius = m_corpseHit->info->m_radius;
        m_corpseHit->flags |= MF_SOLID;
        check = checkPosition(m_corpseHit, m_corpseHit->x, m_corpseHit->y);
        m_corpseHit->height = height; // restore
        m_corpseHit->radius = radius; // restore                      //   ^
        m_corpseHit->flags &= ~MF_SOLID;
    } //   |
    // phares
    if (!check) return true; // doesn't fit here
    return false; // got one, so stop checking
}

bool Map::ITCrossLine(Linedef& ld) {
    if (!(ld.flags & ML_TWOSIDED) || (ld.flags & (ML_BLOCKING | ML_BLOCKMONSTERS)))
        if (!(m_tmBbox[BOXLEFT] > ld.m_bbox[BOXRIGHT] || m_tmBbox[BOXRIGHT] < ld.m_bbox[BOXLEFT] ||
              m_tmBbox[BOXTOP] < ld.m_bbox[BOXBOTTOM] || m_tmBbox[BOXBOTTOM] > ld.m_bbox[BOXTOP]))
            if (m_game->m_mapFormat->pointOnLineSide(m_peX, m_peY, ld) !=
                m_game->m_mapFormat->pointOnLineSide(m_lsX, m_lsY, ld))
                return (false); // line blocks trajectory                   //   ^
    return (true); // line doesn't block trajectory                    //   |
}

bool Map::checkSides(Mobj* actor, int x, int y) {
    int bx, by, xl, xh, yl, yh;

    m_peX = actor->x;
    m_peY = actor->y;
    m_lsX = x;
    m_lsY = y;

    // Here is the bounding box of the trajectory

    m_tmBbox[BOXLEFT] = m_peX < x ? m_peX : x;
    m_tmBbox[BOXRIGHT] = m_peX > x ? m_peX : x;
    m_tmBbox[BOXTOP] = m_peY > y ? m_peY : y;
    m_tmBbox[BOXBOTTOM] = m_peY < y ? m_peY : y;

    // Determine which blocks to look in for blocking lines

    xl = getSafeBlockX(m_tmBbox[BOXLEFT] - m_blockmap.m_xOrigin);
    xh = getSafeBlockX(m_tmBbox[BOXRIGHT] - m_blockmap.m_xOrigin);
    yl = getSafeBlockY(m_tmBbox[BOXBOTTOM] - m_blockmap.m_yOrigin);
    yh = getSafeBlockY(m_tmBbox[BOXTOP] - m_blockmap.m_yOrigin);

    // xl->xh, yl->yh determine the mapblock set to search

    m_validCount++; // prevents checking same line twice
    for (bx = xl; bx <= xh; bx++)
        for (by = yl; by <= yh; by++)
            if (!blockLinesIterator(bx, by, [&](Linedef& ld) { return ITCrossLine(ld); })) return true; //   ^
    return (false); //   |
}

void Map::recursiveSound(Sector* sec, int soundblocks, Mobj* soundtarget) {
    int i;

    // wake up all monsters in this sector
    if (sec->validcount == m_validCount && sec->soundtraversed <= soundblocks + 1) return; // already flooded

    sec->validcount = m_validCount;
    sec->soundtraversed = soundblocks + 1;
    sec->soundtarget = soundtarget;

    for (i = 0; i < sec->m_lines.size(); i++) {
        Linedef* check = sec->m_lines[i];

        if (!(check->flags & ML_TWOSIDED)) continue;

        lineOpening(*check, nullptr);

        if (m_lineOpening.m_range <= 0) continue; // closed door

        Sector* other = m_sidedefs[check->sidenum[m_sidedefs[check->sidenum[0]].sector == sec]].sector;

        if (!(check->flags & ML_SOUNDBLOCK))
            recursiveSound(other, soundblocks, soundtarget);
        else if (!soundblocks)
            recursiveSound(other, 1, soundtarget);
    }
}

void Map::noiseAlert(Mobj* target, Mobj* emitter) {
    Player* targetPlayer = target->player;
    if (target != nullptr && targetPlayer && (targetPlayer->cheats & CF_NOTARGET)) return;

    m_validCount++;
    recursiveSound(emitter->subsector->sector, 0, target);
}

bool Map::PTRNoWayTraverse(Intercept& in) {
    Linedef* ld = in.m_d.line;
    // This linedef
    return ld->special ||
        !( // Ignore specials
               ld->flags & ML_BLOCKING ||
               ( // Always blocking
                   lineOpening(*ld, nullptr), // Find openings
                   m_lineOpening.m_range <= 0 || // No opening
                       m_lineOpening.m_bottom > m_useThing->z + 24 * FRACUNIT || // Too high it blocks
                       m_lineOpening.m_top < m_useThing->z + m_useThing->height // Too low it blocks
                   ));
}

bool Map::checkFov(Mobj* t1, Mobj* t2, Angle fov) {
    Angle angle = m_game->pointToAngle2(t1->x, t1->y, t2->x, t2->y);
    Angle minang = t1->angle - fov / 2;
    Angle maxang = t1->angle + fov / 2;

    return ((minang > maxang) ? angle >= minang || angle <= maxang : angle >= minang && angle <= maxang);
}

Mobj* Map::roughBlockCheck(Mobj* mo, int index, Angle fov) {
    // if (m_game->isHexen())
    //     return Hexen_RoughBlockCheck(mo, index);

    Mobj* link = m_blockmap.m_blocklinks[index];
    while (link) {
        // skip non-shootable actors
        if (!(link->flags & MF_SHOOTABLE)) {
            link = link->bnext;
            continue;
        }

        // skip dormant actors
        if (link->flags2 & MF2_DORMANT) {
            link = link->bnext;
            continue;
        }

        // skip the projectile's owner
        if (link == mo->target.get()) {
            link = link->bnext;
            continue;
        }

        // skip actors on the same "team", unless infighting or deathmatching
        if (mo->target && !((link->flags ^ mo->target->flags) & MF_FRIEND) && mo->target->target.get() != link &&
            !(m_game->m_deathmatch && link->player && mo->target->player)) {
            link = link->bnext;
            continue;
        }

        // skip actors outside of specified FOV
        if (fov > 0 && !checkFov(mo, link, fov)) {
            link = link->bnext;
            continue;
        }

        // skip actors not in line of sight
        if (!checkSight(mo, link)) {
            link = link->bnext;
            continue;
        }

        // all good! return it.
        return link;
    }

    // couldn't find a valid target
    return nullptr;
}

Mobj* Map::roughTargetSearch(Mobj* mo, Angle fov, int distance) {
    int startX = (mo->x - m_blockmap.m_xOrigin) >> MAPBLOCKSHIFT;
    int startY = (mo->y - m_blockmap.m_yOrigin) >> MAPBLOCKSHIFT;

    Mobj* target;
    if (startX >= 0 && startX < m_blockmap.m_columns && startY >= 0 && startY < m_blockmap.m_rows) {
        if ((target = roughBlockCheck(mo, startY * m_blockmap.m_columns + startX, fov))) { // found a target right away
            return target;
        }
    }
    for (int count = 1; count <= distance; count++) {
        int blockX = startX - count;
        int blockY = startY - count;

        if (blockY < 0) {
            blockY = 0;
        } else if (blockY >= m_blockmap.m_rows) {
            blockY = m_blockmap.m_rows - 1;
        }
        if (blockX < 0) {
            blockX = 0;
        } else if (blockX >= m_blockmap.m_columns) {
            blockX = m_blockmap.m_columns - 1;
        }
        int blockIndex = blockY * m_blockmap.m_columns + blockX;
        int firstStop = startX + count;
        if (firstStop < 0) {
            continue;
        }
        if (firstStop >= m_blockmap.m_columns) {
            firstStop = m_blockmap.m_columns - 1;
        }
        int secondStop = startY + count;
        if (secondStop < 0) {
            continue;
        }
        if (secondStop >= m_blockmap.m_rows) {
            secondStop = m_blockmap.m_rows - 1;
        }
        int thirdStop = secondStop * m_blockmap.m_columns + blockX;
        secondStop = secondStop * m_blockmap.m_columns + firstStop;
        firstStop += blockY * m_blockmap.m_columns;
        int finalStop = blockIndex;

        // Trace the first block section (along the top)
        for (; blockIndex <= firstStop; blockIndex++) {
            if ((target = roughBlockCheck(mo, blockIndex, fov))) {
                return target;
            }
        }
        // Trace the second block section (right edge)
        for (blockIndex--; blockIndex <= secondStop; blockIndex += m_blockmap.m_columns) {
            if ((target = roughBlockCheck(mo, blockIndex, fov))) {
                return target;
            }
        }
        // Trace the third block section (bottom edge)
        for (blockIndex -= m_blockmap.m_columns; blockIndex >= thirdStop; blockIndex--) {
            if ((target = roughBlockCheck(mo, blockIndex, fov))) {
                return target;
            }
        }
        // Trace the final block section (left edge)
        for (blockIndex++; blockIndex > finalStop; blockIndex -= m_blockmap.m_columns) {
            if ((target = roughBlockCheck(mo, blockIndex, fov))) {
                return target;
            }
        }
    }
    return nullptr;
}

bool Map::ITPushThing(Mobj* thing) {
    /* killough 10/98: made more general */
    if (!m_game->hasMBFFeatures()
            ? thing->player && !(thing->flags & (MF_NOCLIP | MF_NOGRAVITY))
            : (thing->isSentient() || thing->flags & MF_SHOOTABLE) && !(thing->flags & MF_NOCLIP)) {
        Fixed sx = m_tmPusher->x;
        Fixed sy = m_tmPusher->y;

        Fixed speed = (m_tmPusher->magnitude - ((approxDistance(thing->x - sx, thing->y - sy) >> FRACBITS) >> 1))
            << (FRACBITS - PUSH_FACTOR - 1);

        // killough 10/98: make magnitude decrease with square
        // of distance, making it more in line with real nature,
        // so long as it's still in range with original formula.
        //
        // Removes angular distortion, and makes effort required
        // to stay close to source, grow increasingly hard as you
        // get closer, as expected. Still, it doesn't consider z :(

        if (speed > 0 && m_game->hasMBFFeatures()) {
            int x = (thing->x - sx) >> FRACBITS;
            int y = (thing->y - sy) >> FRACBITS;
            speed = (int)(((uint64_t)m_tmPusher->magnitude << 23) / (x * x + y * y + 1));
        }

        // If speed <= 0, you're outside the effective radius. You also have
        // to be able to see the push/pull source point.

        if (speed > 0 && checkSight(thing, m_tmPusher->source.get())) {
            Angle pushangle = m_game->pointToAngle2(thing->x, thing->y, sx, sy);
            if (m_tmPusher->source->type == MT_PUSH) pushangle.m_value += ANG180; // away
            pushangle.m_value >>= ANGLETOFINESHIFT;
            thing->momx += Fixed::mul(speed, m_game->m_fineCosine[pushangle]);
            thing->momy += Fixed::mul(speed, m_game->m_fineSine[pushangle]);
            thing->intflags |= MIF_SCROLLING;
        }
    }
    return true;
}

}