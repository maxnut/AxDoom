#pragma once

#include "map_types.hpp"
#include "wad/wad.hpp"

#include <memory>
#include <vector>

class Map {
public:
    Map() = default;
    Map(const wad::Map& map);

public:
    // important: these vectors should be resized once on map load and never again
    // because we want to take pointers to the contents
    std::vector<Vertex> m_vertices;
    std::vector<Sector> m_sectors;
    std::vector<Linedef> m_linedefs;
    std::vector<Sidedef> m_sidedefs;
    std::vector<Subsector> m_subsectors;
    std::vector<Seg> m_segs;
    Blockmap m_blockmap;

    std::vector<std::shared_ptr<Mobj>> m_mobjList;
};