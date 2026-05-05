#include "map.hpp"
#include "doom/map_format.hpp"
#include "doom/play/map.hpp"
#include "doom/game.hpp"

#include <algorithm>
#include <stdexcept>

namespace doom {

Map::Map(Game& game, const wad::Map& map) : m_blockmap(map.m_blockmap) {
    m_vertices.reserve(map.m_vertices.size());
    for(auto& wadVtx : map.m_vertices) m_vertices.emplace_back(wadVtx);

    m_sectors.reserve(map.m_sectors.size());
    for(auto& wadSec : map.m_sectors) m_sectors.emplace_back(wadSec);

    m_sidedefs.resize(map.m_sidedefs.size());

    m_linedefs.reserve(map.m_linedefs.size());
    for(auto& wadLine : map.m_linedefs) m_linedefs.emplace_back(wadLine, *this);

    for(size_t i = 0; i < map.m_sidedefs.size(); i++) {
        m_sidedefs[i] = Sidedef(map.m_sidedefs[i], *this);
    }

    for(auto& line : m_linedefs) {
        line.frontsector = m_sidedefs[line.sidenum[0]].sector;
        line.backsector = line.sidenum[1] != NO_INDEX ? m_sidedefs[line.sidenum[1]].sector : 0;
    }

    m_subsectors.reserve(map.m_subsectors.size());
    for(auto& wadSubsector : map.m_subsectors) m_subsectors.emplace_back(wadSubsector);

    m_nodes.reserve(map.m_nodes.size());
    for(auto& wadNode : map.m_nodes) m_nodes.emplace_back(wadNode, *this);

    m_segs.reserve(map.m_segs.size());
    for(auto& wadSeg : map.m_segs) m_segs.emplace_back(wadSeg, *this);

    groupLines();
    initSubsectorLines();

    m_things.reserve(map.m_things.size());
    for(auto& wadThing : map.m_things) m_things.emplace_back(wadThing);
}

int Map::groupLines() {
    for(auto& sub : m_subsectors) {
        Seg* seg = &m_segs[sub.firstline];
        sub.sector = nullptr;
        for(size_t j = 0; j < sub.numlines; j++) {
            if(seg->sidedef) {
                sub.sector = seg->sidedef->sector;
                break;
            }
            seg++;
        }
        if(!sub.sector) {
            throw std::runtime_error("Subsector a part of no sector!");
        }
    }

    int total = m_linedefs.size();

    for(auto& sector : m_sectors) {
        sector.blockbox.clear();
    }

    for(auto& line : m_linedefs) {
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
        // if (comp[comp_sound]) {
        //     sector.soundorg.x = (bbox[BOXRIGHT]+bbox[BOXLEFT])/2;
        //     sector.soundorg.y = (bbox[BOXTOP]+bbox[BOXBOTTOM])/2;
        // }
        // else {
        //e6y: fix sound origin for large levels
            sector.soundorg.m_x = bbox.m_box[BOXRIGHT]/2+bbox.m_box[BOXLEFT]/2;
            sector.soundorg.m_y = bbox.m_box[BOXTOP]/2+bbox.m_box[BOXBOTTOM]/2;
        // }

        // adjust bounding box to map blocks
        int block = Map::getSafeBlockY(bbox.m_box[BOXTOP]-m_blockmap.m_yOrigin+MAXRADIUS);
        block = block >= m_blockmap.m_rows ? m_blockmap.m_rows-1 : block;
        sector.blockbox.m_box[BOXTOP]=block;

        block = Map::getSafeBlockY(bbox.m_box[BOXBOTTOM]-m_blockmap.m_yOrigin-MAXRADIUS);
        block = block < 0 ? 0 : block;
        sector.blockbox.m_box[BOXBOTTOM]=block;

        block = Map::getSafeBlockX(bbox.m_box[BOXRIGHT]-m_blockmap.m_xOrigin+MAXRADIUS);
        block = block >= m_blockmap.m_columns ? m_blockmap.m_columns-1 : block;
        sector.blockbox.m_box[BOXRIGHT]=block;

        block = Map::getSafeBlockX(bbox.m_box[BOXLEFT]-m_blockmap.m_xOrigin-MAXRADIUS);
        block = block < 0 ? 0 : block;
        sector.blockbox.m_box[BOXLEFT]=block;
    }

    return total;
}

int Map::getSafeBlockX(int coord) {
    coord >>= MAPBLOCKSHIFT;

    // If x is LE than those special values, interpret as positive.
    // Otherwise, leave it as it is.
    // if (comperr(comperr_blockmap) && coord <= blockmapxneg)
    //     return coord & 0x1FF; // Broke width boundary

    return coord;
}

int Map::getSafeBlockY(int coord) {
    coord >>= MAPBLOCKSHIFT;

    // If y is LE than those special values, interpret as positive.
    // Otherwise, leave it as it is.
    // if (comperr(comperr_blockmap) && coord <= blockmapyneg)
    //     return coord & 0x1FF; // Broke width boundary

    return coord;
}

bool Map::PITGetSectors(Game& game, Linedef& ld) {
    if (m_tmbbox.m_box[BOXRIGHT]  <= ld.m_bbox.m_box[BOXLEFT]   ||
        m_tmbbox.m_box[BOXLEFT]   >= ld.m_bbox.m_box[BOXRIGHT]  ||
        m_tmbbox.m_box[BOXTOP]    <= ld.m_bbox.m_box[BOXBOTTOM] ||
        m_tmbbox.m_box[BOXBOTTOM] >= ld.m_bbox.m_box[BOXTOP]) {
        return true;
    }

    if (game.m_mapFormat->boxOnLineSide(m_tmbbox, ld) != -1) {
        return true;
    }

    addSecnode(ld.frontsector, m_tmthing);

    if (ld.backsector && ld.backsector != ld.frontsector) {
        addSecnode(ld.backsector, m_tmthing);
    }

    return true;
}

// bool Map::PITCheckLine(Game& game, Linedef& ld) {
//     if (m_tmbbox.m_box[BOXRIGHT]  <= ld.m_bbox.m_box[BOXLEFT]   ||
//         m_tmbbox.m_box[BOXLEFT]   >= ld.m_bbox.m_box[BOXRIGHT]  ||
//         m_tmbbox.m_box[BOXTOP]    <= ld.m_bbox.m_box[BOXBOTTOM] ||
//         m_tmbbox.m_box[BOXBOTTOM] >= ld.m_bbox.m_box[BOXTOP]) {
//         return true;
//     }

//     if (game.m_mapFormat->boxOnLineSide(m_tmbbox, ld) != -1) {
//         return true;
//     }
// }

bool Map::blockLineIterator(Game& game, int x, int y, std::function<bool(Game& game, Linedef&)> func) {
    if (x<0 || y<0 || x>=m_blockmap.m_columns || y>=m_blockmap.m_rows) {
        return true;
    }

    size_t idx = y * m_blockmap.m_columns + x;

    if(game.m_mapFormat->polyobjs) {}

    auto& list = m_blockmap.m_blocklist.at(idx);
    size_t i = 0;
    // if ((!game.hasDemoCompatibility() && !game.isMBF21()) || (game.isMBF21() && skipblstart)) {
    //     i++;
    // }
    for(; i < list.size(); i++) {
        Linedef& line = m_linedefs[i];
        if(line.validcount == m_validcount) continue;
        line.validcount = m_validcount;
        if(!func(game, line)) return false;
    }
    return true;
}

bool Map::blockLineIterator2(Game& game, int x, int y, std::function<bool(Game& game, Linedef&)> func) {
    if (x<0 || y<0 || x>=m_blockmap.m_columns || y>=m_blockmap.m_rows) {
        return true;
    }

    size_t idx = y * m_blockmap.m_columns + x;

    if(game.m_mapFormat->polyobjs) {}

    auto& list = m_blockmap.m_blocklist.at(idx);
    size_t i = 0;
    // if ((!game.hasDemoCompatibility() && !game.isMBF21()) || (game.isMBF21() && skipblstart)) {
    //     i++;
    // }
    for(; i < list.size(); i++) {
        Linedef& line = m_linedefs[i];
        if(line.validcount2 == m_validcount2) continue;
        line.validcount2 = m_validcount2;
        if(!func(game, line)) return false;
    }
    return true;
}

void Map::addSecnode(Sector* sector, Mobj* mobj) {
    if(std::find(sector->m_touchingMobjs.begin(), sector->m_touchingMobjs.end(), mobj) == sector->m_touchingMobjs.end()) {
        sector->m_touchingMobjs.push_back(mobj);
    }
    if(std::find(mobj->m_touchingSectors.begin(), mobj->m_touchingSectors.end(), sector) == mobj->m_touchingSectors.end()) {
        mobj->m_touchingSectors.push_back(sector);
    }
}

void Map::createSecnodeList(Game& game, Mobj* thing, Fixed x, Fixed y) {
    m_tmthing = thing;
    m_tmx = x;
    m_tmy = y;

    m_tmbbox.m_box[BOXTOP]  = y + m_tmthing->radius;
    m_tmbbox.m_box[BOXBOTTOM] = y - m_tmthing->radius;
    m_tmbbox.m_box[BOXRIGHT]  = x + m_tmthing->radius;
    m_tmbbox.m_box[BOXLEFT]   = x - m_tmthing->radius;

    m_validcount2++; // used to make sure we only process a line once

    int xl = Map::getSafeBlockX(m_tmbbox.m_box[BOXLEFT] - m_blockmap.m_xOrigin);
    int xh = Map::getSafeBlockX(m_tmbbox.m_box[BOXRIGHT] - m_blockmap.m_xOrigin);
    int yl = Map::getSafeBlockY(m_tmbbox.m_box[BOXBOTTOM] - m_blockmap.m_yOrigin);
    int yh = Map::getSafeBlockY(m_tmbbox.m_box[BOXTOP] - m_blockmap.m_yOrigin);

    for (int bx=xl ; bx<=xh ; bx++) {
        for (int by=yl ; by<=yh ; by++) {
            blockLineIterator2(game, bx,by, [&](Game& game, Linedef& linedef) {
                return PITGetSectors(game, linedef);
            });
        }
    }

    addSecnode(thing->subsector->sector, thing);

      /* cph -
   * This is the strife we get into for using global variables. tmthing
   *  is being used by several different functions calling
   *  P_BlockThingIterator, including functions that can be called *from*
   *  P_BlockThingIterator. Using a global tmthing is not reentrant.
   * OTOH for Boom/MBF demos we have to preserve the buggy behavior.
   *  Fun. We restore its previous value unless we're in a Boom/MBF demo.
   */
//   if (!prboom_comp[PC_FORCE_LXDOOM_DEMO_COMPATIBILITY].state)
//   if ((compatibility_level < boom_compatibility_compatibility) ||
//       (compatibility_level >= prboom_3_compatibility))
//     tmthing = saved_tmthing;
//   /* And, duh, the same for tmx/y - cph 2002/09/22
//    * And for tmbbox - cph 2003/08/10 */
//   if ((compatibility_level < boom_compatibility_compatibility) /* ||
//       (compatibility_level >= prboom_4_compatibility) */) {
//     tmx = saved_tmx, tmy = saved_tmy;
//     if (tmthing) {
//       tmbbox[BOXTOP]  = tmy + tmthing->radius;
//       tmbbox[BOXBOTTOM] = tmy - tmthing->radius;
//       tmbbox[BOXRIGHT]  = tmx + tmthing->radius;
//       tmbbox[BOXLEFT]   = tmx - tmthing->radius;
//     }
//   }
}

void Map::initSubsectorLines() {
    size_t count = 0;
    m_sslineIndices.resize(m_subsectors.size() + 1);
    
    for(size_t num = 0; num < m_subsectors.size(); num++) {
        auto& subsector = m_subsectors[num];
        size_t last = subsector.firstline + subsector.numlines;
        m_sslineIndices[num] = count;
    
        for(size_t i = subsector.firstline; i < last; i++) {
            auto& seg = m_segs[i];
            if(!seg.linedef) continue;
            seg.linedef->validcount = 0;
            seg.linedef->validcount2 = 0;
        }

        for(size_t i = subsector.firstline; i < last; i++) {
            auto& seg = m_segs[i];
            if(!seg.linedef || seg.linedef->validcount == 1) continue;
            seg.linedef->validcount = 1;
            count++;
        }
    }

    m_sslineIndices[m_subsectors.size()] = count;

    m_ssLines.resize(count);
    count = 0;

    for(size_t num = 0; num < m_subsectors.size(); num++) {
        auto& subsector = m_subsectors[num];
        size_t last = subsector.firstline + subsector.numlines;

        for(size_t i = subsector.firstline; i < last; i++) {
            auto& seg = m_segs[i];
            if(!seg.linedef) continue;
            seg.linedef->validcount = 0;
            seg.linedef->validcount2 = 0;
        }

        for(size_t i = subsector.firstline; i < last; i++) {
            auto& seg = m_segs[i];
            if(!seg.linedef || seg.linedef->validcount == 1) continue;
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

    for(auto& line : m_linedefs) {
        line.validcount = 0;
        line.validcount2 = 0;
    }
}

}