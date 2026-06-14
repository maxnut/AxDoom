#pragma once

#include "map_types.hpp"
#include "wad/wad.hpp"

#include <functional>
#include <unordered_map>
#include <vector>

namespace doom {

class Player;

constexpr int MAPBLOCKUNITS =   128;
constexpr int MAPBLOCKSIZE =    (MAPBLOCKUNITS*FRACUNIT);
constexpr int MAPBLOCKSHIFT =   (FRACBITS+7);
constexpr int MAPBMASK =        (MAPBLOCKSIZE-1);
constexpr int MAPBTOFRAC =      (MAPBLOCKSHIFT-FRACBITS);

constexpr int PT_ADDLINES = 1;
constexpr int PT_ADDTHINGS = 2;
constexpr int PT_EARLYOUT = 4;

constexpr int MAPBITS = 12;
constexpr int FRACTOMAPBITS = (FRACBITS-MAPBITS);

class Map {
public:
    Map() = default;
    Map(Game* game, const wad::Map& map);

    static int getSafeBlockX(int coord);
    static int getSafeBlockY(int coord);

    void spawnSpecials();
    void createSecnodeList(Mobj* thing, Fixed x, Fixed y);
    void slideMove(Mobj* mo);
    void bounceWall(Mobj* mo);
    void applyTorque(Mobj* mo);
    void useLines(Player* player);
    void lineAttack(Mobj* t1, Angle angle, Fixed distance, Fixed slope, int damage);
    bool blockLinesIterator(int x, int y, std::function<bool(Linedef&)> func);
    bool blockLinesIterator2(int x, int y, std::function<bool(Linedef&)> func);
    bool blockThingsIterator(int x, int y, std::function<bool(Mobj*)> func);
    bool pathTraverse(Fixed x1, Fixed y1, Fixed x2, Fixed y2, int flags, std::function<bool(Intercept&)> func);
    bool checkPosition(Mobj* thing, Fixed x, Fixed y);
    bool checkSector(Sector* sector, int crunch);
    bool changeSector(Sector* sector, int crunch);
    bool ITChangeSector(Mobj* thing);
    bool thingHeightClip(Mobj* thing);
    bool tryMove(Mobj* thing, Fixed x, Fixed y, bool dropoff);
    int untouched(Linedef& line);
    int getMoveFactor(Mobj* mo, int* frictionp);
    const std::vector<Sector*>& getSectorsForTag(int64_t tag) { return m_sectorsForTag.at(tag); }
    Fixed aimLineAttack(Mobj* t1, Angle angle, Fixed distance, uint64_t mask);

private:
    int groupLines();
    bool ITGetSectors(Linedef& ld);
    bool ITCheckLine(Linedef& ld);
    bool ITAddLineIntercepts(Linedef& ld);
    bool ITApplyTorque(Linedef& ld);
    bool ITAddThingIntercepts(Mobj* thing);
    bool PTRSlideTraverse(Intercept& intercept);
    bool PTRBounceTraverse(Intercept& intercept);
    bool PTRUseTraverse(Intercept& intercept);
    bool PTRAimTraverse(Intercept& intercept);
    bool PTRShootTraverse(Intercept& intercept);
    bool ITCheckThing(Mobj* thing);
    bool getMidTexturePosition(const Linedef& line, int sideno, Fixed& top, Fixed& bottom);
    bool traverseIntercepts(std::function<bool(Intercept&)> func, Fixed maxFrac);
    void loadGLZSegs(Game* game, const wad::Map& map, int type);
    void addSecnode(Sector* sector, Mobj* mobj);
    void initSubsectorLines();
    void lineOpening(Linedef& linedef, const Mobj* actor);
    void lineOpening3dMidtex(Linedef& linedef, const Mobj* actor);
    void hitSlideLine(Linedef& linedef);
    Fixed interceptVector(const Divline& v2, const Divline& v1);
    Fixed interceptVector2(const Divline& v2, const Divline& v1);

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

    bool m_floatOk, m_fellDown, m_noFit;
    int m_validCount = 1, m_validCount2 = 1;
    int m_tmFlags, m_tmUnstuck;
    int m_crushChange;
    int m_laDamage = 0;
    uint64_t m_aimFlagsMask = 0;
    LumpTexture m_tmFloorpic;
    Mobj* m_tmThing = nullptr;
    Mobj* m_blockingMobj = nullptr;
    Mobj* m_slideMo = nullptr;
    Mobj* m_useThing = nullptr;
    Mobj* m_lineTarget = nullptr;
    Mobj* m_shootThing = nullptr;
    Linedef* m_bestSlideLine = nullptr;
    Linedef* m_floorLine = nullptr, *m_blockLine = nullptr, *m_ceilingLine = nullptr;
    Fixed m_bestSlideFrac;
    Fixed m_tmX, m_tmY;
    Fixed m_tmXMove, m_tmYMove;
    Fixed m_tmFloorZ, m_tmCeilingZ, m_tmDropoffZ;
    Fixed m_shootZ = 0;
    Fixed m_topSlope = 0, m_bottomSlope = 0;
    Fixed m_attackRange = 0;
    Fixed m_aimSlope = 0;
    BoundingBox m_tmBbox;
    LineOpening m_lineOpening;
    Divline m_trace;
    std::vector<Linedef*> m_specHits;
    std::vector<Intercept> m_intercepts;
    std::unordered_map<int64_t, std::vector<Sector*>> m_sectorsForTag;

    Game* m_game = nullptr;
};

}