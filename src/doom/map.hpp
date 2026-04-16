#pragma once

#include "map_types.hpp"
#include "wad/wad.hpp"

#include <memory>
#include <vector>

namespace doom {

constexpr int MAPBLOCKUNITS =   128;
constexpr int MAPBLOCKSIZE =    (MAPBLOCKUNITS*FRACUNIT);
constexpr int MAPBLOCKSHIFT =   (FRACBITS+7);
constexpr int MAPBMASK =        (MAPBLOCKSIZE-1);
constexpr int MAPBTOFRAC =      (MAPBLOCKSHIFT-FRACBITS);

constexpr int MAPBITS = 12;
constexpr int FRACTOMAPBITS = (FRACBITS-MAPBITS);

class Map {
public:
    Map() = default;
    Map(const wad::Map& map);

    static int getSafeBlockX(int coord);
    static int getSafeBlockY(int coord);

private:
    int groupLines();

public:
    // important: these vectors should be resized once on map load and never again
    // because we want to take pointers to the contents
    std::vector<Vertex> m_vertices;
    std::vector<Sector> m_sectors;
    std::vector<Linedef> m_linedefs;
    std::vector<Sidedef> m_sidedefs;
    std::vector<Subsector> m_subsectors;
    std::vector<Seg> m_segs;
    std::vector<Thing> m_things;
    Blockmap m_blockmap;

    std::vector<std::shared_ptr<Mobj>> m_mobjList;
};

}