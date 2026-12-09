#pragma once

#include "map_types.hpp"
#include "wad/wad.hpp"

namespace doom {

class Player;
class Pusher;

constexpr int MAPBLOCKUNITS = 128;
constexpr int MAPBLOCKSIZE = (MAPBLOCKUNITS * FRACUNIT);
constexpr int MAPBLOCKSHIFT = (FRACBITS + 7);
constexpr int MAPBMASK = (MAPBLOCKSIZE - 1);
constexpr int MAPBTOFRAC = (MAPBLOCKSHIFT - FRACBITS);

constexpr int PT_ADDLINES = 1;
constexpr int PT_ADDTHINGS = 2;
constexpr int PT_EARLYOUT = 4;

constexpr int MAPBITS = 12;
constexpr int FRACTOMAPBITS = (FRACBITS - MAPBITS);

class Map {
public:
    Map() = default;
    Map(Game* game, const wad::Map& map);

    int getSafeBlockX(int coord);
    int getSafeBlockY(int coord);
    int untouched(Linedef& line);
    int getMoveFactor(Mobj* mo, int* frictionp);
    int splashDamage(Fixed dist);

    void spawnSpecials();
    void spawnVanillaExtras();
    void createSecnodeList(Mobj* thing, Fixed x, Fixed y);
    void slideMove(Mobj* mo);
    void bounceWall(Mobj* mo);
    void applyTorque(Mobj* mo);
    void useLines(Player* player);
    void lineAttack(Mobj* t1, Angle angle, Fixed distance, Fixed slope, int damage);
    void radiusAttack(Mobj* spot, Mobj* source, int damage, int distance, int flags);
    void mapStart();
    void mapEnd() { m_tmThing = nullptr; }
    void recursiveSound(Sector* sec, int soundblocks, Mobj* soundtarget);
    void noiseAlert(Mobj* target, Mobj* emitter);

    template <typename F>
    bool blockLinesIterator(int x, int y, F&& func);
    bool blockLinesIterator2(int x, int y, std::function<bool(Linedef&)> func);
    template <typename F>
    bool blockThingsIterator(int x, int y, F&& func);
    bool pathTraverse(Fixed x1, Fixed y1, Fixed x2, Fixed y2, int flags, std::function<bool(Intercept&)> func);
    bool checkPosition(Mobj* thing, Fixed x, Fixed y);
    bool checkSector(Sector* sector, int crunch);
    bool changeSector(Sector* sector, int crunch);
    bool ITChangeSector(Mobj* thing);
    bool ITFindTarget(Mobj* thing);
    bool ITRadiusAttack(Mobj* thing);
    bool ITVileCheck(Mobj* thing);
    bool ITPushThing(Mobj* thing);
    bool ITAvoidDropoff(Linedef& line);
    bool thingHeightClip(Mobj* thing);
    bool tryMove(Mobj* thing, Fixed x, Fixed y, int dropoff);
    bool teleportMove(Mobj* mo, Fixed x, Fixed y, bool boss);
    bool crossSubsectorPrBoom(int num);
    bool crossSubsectorDoom(int num);
    bool crossSubsectorBoom(int num);
    bool crossSubsectorPoly(int num);
    bool crossBSPNodePrBoom(int bspnum);
    bool crossBSPNodeLxDoom(int bspnum);
    bool crossBSPNode(int bspnum);
    bool checkSight(Mobj* t1, Mobj* t2);
    bool checkSight12(Mobj* t1, Mobj* t2);
    bool checkSides(Mobj* actor, int x, int y);
    bool checkFov(Mobj* t1, Mobj* t2, Angle fov);

    short getFloorLightLevel(Sector* sec);
    short getCeilingLightLevel(Sector* sec);

    const std::vector<Sector*>& getSectorsForTag(int64_t tag) { return m_sectorsForTag[tag]; }
    const std::vector<Linedef*>& getLinesForTag(int64_t tag) { return m_linesForTag[tag]; }

    Fixed aimLineAttack(Mobj* t1, Angle angle, Fixed distance, uint64_t mask);

    Sector* getSectorAtNullAddress();

    Mobj* roughBlockCheck(Mobj* mo, int index, Angle fov);
    Mobj* roughTargetSearch(Mobj* mo, Angle fov, int distance);

private:
    int groupLines();
    int divlineSide(Fixed x, Fixed y, const Divline& node);
    int divlineCrossed(Fixed x1, Fixed y1, Fixed x2, Fixed y2, Divline& node);
    bool ITGetSectors(Linedef& ld);
    bool ITCheckLine(Linedef& ld);
    bool ITAddLineIntercepts(Linedef& ld);
    bool ITApplyTorque(Linedef& ld);
    bool ITCrossLine(Linedef& ld);
    bool ITAddThingIntercepts(Mobj* thing);
    bool PTRSlideTraverse(Intercept& intercept);
    bool PTRBounceTraverse(Intercept& intercept);
    bool PTRUseTraverse(Intercept& intercept);
    bool PTRAimTraverse(Intercept& intercept);
    bool PTRShootTraverse(Intercept& intercept);
    bool PTRSightTraverse(Intercept& intercept);
    bool PTRNoWayTraverse(Intercept& intercept);
    bool ITCheckThing(Mobj* thing);
    bool ITStompThing(Mobj* thing);
    bool getMidTexturePosition(const Linedef& line, int sideno, Fixed& top, Fixed& bottom);
    bool traverseIntercepts(std::function<bool(Intercept&)> func, Fixed maxFrac);
    bool sightTraverseIntercepts();
    bool sightBlockLinesIterator(int x, int y);
    bool sightCheckLine(Linedef& ld);
    bool sightPathTraverse(Fixed x1, Fixed y1, Fixed x2, Fixed y2);
    void loadGLZSegs(Game* game, const wad::Map& map, int type);
    SecNode* addSecnode(Sector* sector, Mobj* mobj, SecNode* nextNode);
    void initSubsectorLines();
    void lineOpening(Linedef& linedef, const Mobj* actor);
    void lineOpening3dMidtex(Linedef& linedef, const Mobj* actor);
    void hitSlideLine(Linedef& linedef);
    void rejectOverrun(uint32_t length, int totallines);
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
    std::vector<uint8_t> m_reject;
    Blockmap m_blockmap;

    bool m_floatOk = false, m_fellDown = false, m_noFit = false;
    bool m_currentAllAround = false;
    bool m_telefrag = false;
    int m_episode = 1, m_mapNum = 1;
    int m_validCount = 1, m_validCount2 = 1;
    int m_tmFlags = 0, m_tmUnstuck = 0;
    int m_crushChange = 0;
    int m_laDamage = 0;
    int m_vileTryRadius = 0;
    int m_peX = 0;
    int m_peY = 0;
    int m_lsX = 0;
    int m_lsY = 0;
    uint64_t m_aimFlagsMask = 0;
    LumpTexture m_tmFloorpic;
    SecNode* m_sectorList = nullptr;
    Mobj* m_tmThing = nullptr;
    Mobj* m_blockingMobj = nullptr;
    Mobj* m_slideMo = nullptr;
    Mobj* m_useThing = nullptr;
    Mobj* m_lineTarget = nullptr;
    Mobj* m_shootThing = nullptr;
    Mobj* m_currentActor = nullptr;
    Mobj* m_corpseHit = nullptr;
    Mobj* m_vileObj = nullptr;
    Linedef* m_bestSlideLine = nullptr;
    Linedef *m_floorLine = nullptr, *m_blockLine = nullptr, *m_ceilingLine = nullptr;
    Pusher* m_tmPusher = nullptr;
    Fixed m_bestSlideFrac = 0;
    Fixed m_tmX = 0, m_tmY = 0;
    Fixed m_tmXMove = 0, m_tmYMove = 0;
    Fixed m_tmFloorZ = 0, m_tmCeilingZ = 0, m_tmDropoffZ = 0;
    Fixed m_shootZ = 0;
    Fixed m_sightZStart = 0;
    Fixed m_topSlope = 0, m_bottomSlope = 0;
    Fixed m_attackRange = 0;
    Fixed m_aimSlope = 0;
    Fixed m_dropoffDeltaX = 0, m_dropoffDeltaY = 0, m_floorZ = 0;
    Fixed m_vileTryX = 0, m_vileTryY = 0;
    BoundingBox m_tmBbox;
    LineOpening m_lineOpening;
    Divline m_trace;
    LineOfSight m_los;
    Bomb m_bomb;
    std::vector<Linedef*> m_specHits;
    std::vector<Intercept> m_intercepts;
    std::unordered_map<int64_t, std::vector<Sector*>> m_sectorsForTag;
    std::unordered_map<int64_t, std::vector<Linedef*>> m_linesForTag;
    std::array<int, 3> m_sightcounts; // is this even needed

    Game* m_game = nullptr;
};

}