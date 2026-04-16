#include "map.hpp"
#include "doom/play/map.hpp"
#include <stdexcept>

namespace doom {

Map::Map(const wad::Map& map) : m_blockmap(map.m_blockmap) {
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

    m_segs.reserve(map.m_segs.size());
    for(auto& wadSeg : map.m_segs) m_segs.emplace_back(wadSeg, *this);

    groupLines();

    m_things.reserve(map.m_things.size());
    for(auto& wadThings : map.m_things) m_things.emplace_back(wadThings);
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


}