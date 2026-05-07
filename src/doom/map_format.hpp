#pragma once

#include "map_types.hpp"

namespace doom {

constexpr int VF_DOOM =    0x01;
constexpr int VF_HERETIC = 0x02;
constexpr int VF_HEXEN =   0x04;
constexpr int VF_ZDOOM =   0x08;

class MapFormat {
public:
    MapFormat(Game* game) : m_game(game) {}
    virtual ~MapFormat() = default;

    virtual void initSectorSpecial(Sector*, int) = 0;
    // virtual void playerInSpecialSector(playerT*, Sector*) = 0;
    virtual bool mobjInSpecialSector(Mobj*) = 0;
    virtual void spawnScroller(Linedef*, int) = 0;
    virtual void spawnFriction(Linedef*) = 0;
    virtual void spawnPusher(Linedef*) = 0;
    virtual void spawnExtra(Linedef*, int) = 0;
    virtual void crossSpecialLine(Linedef *, int, Mobj *, bool) = 0;
    virtual void shootSpecialLine(Mobj *, Linedef *) = 0;
    virtual bool testActivateLine(Linedef *, Mobj *, int, LineActivation) = 0;
    virtual bool executeLineSpecial(int, int *, Linedef *, int, Mobj *) = 0;
    virtual void postProcessLineSpecial(Linedef *) = 0;
    virtual void postProcessSidedefSpecial(Sidedef *, const char*, const char*, const char*, Sector *, int) = 0;
    virtual void animateSurfaces(void) = 0;
    virtual void checkImpact(Mobj *) = 0;
    virtual void translateLineFlags(unsigned int *, LineActivation *) = 0;
    virtual void applySectorMovementSpecial(Mobj *, int) = 0;
    // virtual void tVerticalDoor(vldoorT *) = 0;
    // virtual void tMoveFloor(floormoveT *) = 0;
    // virtual void tMoveCeiling(ceilingT *) = 0;
    // virtual void tBuildPillar(pillarT *) = 0;
    // virtual void tPlatRaise(platT *) = 0;
    virtual int evTeleport(short, int, Linedef *, int, Mobj *, int) = 0;
    // virtual void playerThrust(playerT* player, Angle angle, Fixed move) = 0;
    virtual void buildMobjhingIdList(void) = 0;
    virtual void addMobjhingId(Mobj *, short) = 0;
    virtual void removeMobjhingId(Mobj *) = 0;
    virtual void iterateSpechit(Mobj*, Fixed, Fixed) = 0;
    virtual int pointOnSide(Fixed, Fixed, const Node& node) = 0;
    virtual int pointOnLineSide(Fixed x, Fixed y, const Linedef& line) = 0;
    virtual int pointOnDivlineSide(Fixed x, Fixed y, const Divline& line) = 0;

    int boxOnLineSide(BoundingBox& bbox, const Linedef& line);

public:
    bool zdoom;
    bool hexen;
    bool polyobjs;
    bool acs;
    bool thing_id;
    bool sndseq;
    bool animdefs;
    bool doublesky;
    bool map99;
    short generalized_mask;
    LineActication switch_activation;
    size_t mapthing_size;
    size_t maplinedef_size;
    int mt_push;
    int mt_pull;
    int dn_polyanchor;
    int dn_polyspawn_start;
    int dn_polyspawn_hurt;
    int dn_polyspawn_end;
    int visibility;

protected:
    Game* m_game = nullptr;
};

class DoomMapFormat : public MapFormat {
public:
    DoomMapFormat(Game* game);

    void initSectorSpecial(Sector*, int) override {};
    // virtual void playerInSpecialSector(playerT*, Sector*) {};
    bool mobjInSpecialSector(Mobj*) override { return false; };
    void spawnScroller(Linedef*, int) override {};
    void spawnFriction(Linedef*) override {};
    void spawnPusher(Linedef*) override {};
    void spawnExtra(Linedef*, int) override {};
    void crossSpecialLine(Linedef *, int, Mobj *, bool) override;
    void shootSpecialLine(Mobj *, Linedef *) override {};
    bool testActivateLine(Linedef *, Mobj *, int, LineActivation) override { return false; };
    bool executeLineSpecial(int, int *, Linedef *, int, Mobj *) override { return false; };
    void postProcessLineSpecial(Linedef *) override {};
    void postProcessSidedefSpecial(Sidedef *, const char*, const char*, const char*, Sector *, int) override {};
    void animateSurfaces(void) override {};
    void checkImpact(Mobj *) override {}; // nothing in doom
    void translateLineFlags(unsigned int *, LineActivation *) override {};
    void applySectorMovementSpecial(Mobj *, int) override {};
    // virtual void tVerticalDoor(vldoorT *) {};
    // virtual void tMoveFloor(floormoveT *) {};
    // virtual void tMoveCeiling(ceilingT *) {};
    // virtual void tBuildPillar(pillarT *) {};
    // virtual void tPlatRaise(platT *) {};
    int evTeleport(short, int, Linedef *, int, Mobj *, int) override { return -1; };
    // virtual void playerThrust(playerT* player, Angle angle, Fixed move) {};
    void buildMobjhingIdList(void) override {};
    void addMobjhingId(Mobj *, short) override {};
    void removeMobjhingId(Mobj *) override {};
    void iterateSpechit(Mobj*, Fixed, Fixed) override;
    int pointOnSide(Fixed, Fixed, const Node& node) override;
    int pointOnLineSide(Fixed x, Fixed y, const Linedef& line) override;
    int pointOnDivlineSide(Fixed x, Fixed y, const Divline& line) override;
};

}