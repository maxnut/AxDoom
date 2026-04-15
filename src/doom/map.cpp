#include "map.hpp"

Map::Map(const wad::Map& map) : m_blockmap(map.m_blockmap) {
    m_vertices.reserve(map.m_vertices.size());
    for(auto& wadVtx : map.m_vertices) m_vertices.emplace_back(wadVtx);

    m_sectors.reserve(map.m_sectors.size());
    for(auto& wadSec : map.m_sectors) m_sectors.emplace_back(wadSec);

    m_linedefs.reserve(map.m_linedefs.size());
    for(auto& wadLine : map.m_linedefs) m_linedefs.emplace_back(wadLine, *this);

    m_sidedefs.reserve(map.m_sidedefs.size());
    for(auto& wadSide : map.m_sidedefs) m_sidedefs.emplace_back(wadSide, *this);

    for(auto& line : m_linedefs) {
        line.frontsector = m_sidedefs[line.sidenum[0]].sector;
        line.backsector = line.sidenum[1] != NO_INDEX ? m_sidedefs[line.sidenum[1]].sector : 0;
    }

    m_subsectors.reserve(map.m_subsectors.size());
    for(auto& wadSubsector : map.m_subsectors) m_subsectors.emplace_back(wadSubsector);

    m_segs.reserve(map.m_segs.size());
    for(auto& wadSeg : map.m_segs) m_segs.emplace_back(wadSeg, *this);
}