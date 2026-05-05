#pragma once

#include "map_types.hpp"
#include "wad/wad.hpp"

#include <functional>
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
    Map(Game& game, const wad::Map& map);

    static int getSafeBlockX(int coord);
    static int getSafeBlockY(int coord);

    void createSecnodeList(Game& game, Mobj* thing, Fixed x, Fixed y);
    bool blockLineIterator(Game& game, int x, int y, std::function<bool(Game& game, Linedef&)> func);
    bool blockLineIterator2(Game& game, int x, int y, std::function<bool(Game& game, Linedef&)> func);

private:
    int groupLines();
    bool PITGetSectors(Game& game, Linedef& ld);
    bool PITCheckLine(Game& game, Linedef& ld);
    void addSecnode(Sector* sector, Mobj* mobj);
    void initSubsectorLines();

public:
    // important: these vectors should be resized once on map load and never again
    // because we want to take pointers to the contents
    std::vector<Vertex> m_vertices;
    std::vector<Sector> m_sectors;
    std::vector<Linedef> m_linedefs;
    std::vector<Sidedef> m_sidedefs;
    std::vector<Subsector> m_subsectors;
    std::vector<Node> m_nodes;
    std::vector<Seg> m_segs;
    std::vector<Thing> m_things;
    std::vector<Ssline> m_ssLines;
    std::vector<int> m_sslineIndices;
    Blockmap m_blockmap;

    int m_validcount = 1, m_validcount2 = 1;
    Mobj* m_tmthing = nullptr;
    Fixed m_tmx, m_tmy;
    BoundingBox m_tmbbox;
};

}