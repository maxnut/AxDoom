#pragma once

#include "map_types.hpp"

namespace doom {

constexpr int VF_DOOM = 0x01;
constexpr int VF_HERETIC = 0x02;
constexpr int VF_HEXEN = 0x04;
constexpr int VF_ZDOOM = 0x08;

class Player;
class Door;
class Plat;
class Floor;
class Ceiling;

class MapFormat {
public:
    enum DoorType {
        door_type_none = -1,
        door_type_red,
        door_type_blue,
        door_type_yellow,
        door_type_unknown = door_type_yellow,
        door_type_multiple
    };

    MapFormat(Game* game)
        : m_game(game) {}
    virtual ~MapFormat() = default;

    virtual void initSectorSpecial(Sector*, int) = 0;
    virtual void playerInSpecialSector(Player*, Sector*) = 0;
    virtual bool mobjInSpecialSector(Mobj*) = 0;
    virtual void spawnScroller(Linedef*, int) = 0;
    virtual void spawnFriction(Linedef*) = 0;
    virtual void spawnPusher(Linedef*) = 0;
    virtual void spawnExtra(Linedef*, int) = 0;
    virtual void crossSpecialLine(Linedef*, int, Mobj*, bool) = 0;
    virtual void shootSpecialLine(Mobj*, Linedef*) = 0;
    virtual bool testActivateLine(Linedef*, Mobj*, int, LineActivation) = 0;
    virtual bool executeLineSpecial(int, int*, Linedef*, int, Mobj*) = 0;
    virtual void postProcessLineSpecial(Linedef*, Map&) = 0;
    virtual void postProcessSidedefSpecial(Sidedef*, const std::string& midtex) = 0;
    virtual void animateSurfaces(void) = 0;
    virtual void checkImpact(Mobj*) = 0;
    virtual void translateLineFlags(unsigned int*, LineActivation*) = 0;
    virtual void applySectorMovementSpecial(Mobj*, int) = 0;
    virtual void verticalDoor(Door*) = 0;
    virtual void moveFloor(Floor*) = 0;
    virtual void moveCeiling(Ceiling*) = 0;
    // virtual void tBuildPillar(pillarT *) = 0;
    virtual void platRaise(Plat*) = 0;
    virtual int evTeleport(short, int, Linedef*, int, Mobj*, int) = 0;
    virtual void playerThrust(Player* player, Angle angle, Fixed move) = 0;
    virtual void buildMobjhingIdList(void) = 0;
    virtual void addMobjhingId(Mobj*, short) = 0;
    virtual void removeMobjhingId(Mobj*) = 0;
    virtual void iterateSpechit(Mobj*, Fixed, Fixed) = 0;
    virtual int pointOnSide(Fixed, Fixed, const Node& node) = 0;
    virtual int pointOnLineSide(Fixed x, Fixed y, const Linedef& line) = 0;
    virtual int pointOnDivlineSide(Fixed x, Fixed y, const Divline& line) = 0;

    int boxOnLineSide(BoundingBox& bbox, const Linedef& line);
    DoorType doorType(const Linedef& line);
    bool isExitLine(const Linedef& line);
    bool isSecretExitLine(const Linedef& line);
    bool isDeathExitLine(const Linedef& line);
    bool isDeathSecretExitLine(const Linedef& line);

protected:
    void applySectorFriction(int tag, int value, bool useThinker);
    void addPusher(int type, int xMag, int yMag, Mobj* source, int affectee);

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

    void initSectorSpecial(Sector*, int) override;
    void playerInSpecialSector(Player*, Sector*) override;
    bool mobjInSpecialSector(Mobj*) override;
    void spawnScroller(Linedef*, int) override;
    void spawnFriction(Linedef*) override;
    void spawnPusher(Linedef*) override;
    void spawnExtra(Linedef*, int) override;
    void crossSpecialLine(Linedef*, int, Mobj*, bool) override;
    void shootSpecialLine(Mobj*, Linedef*) override;
    bool testActivateLine(Linedef*, Mobj*, int, LineActivation) override { return false; };
    bool executeLineSpecial(int, int*, Linedef*, int, Mobj*) override { return false; };
    void postProcessLineSpecial(Linedef*, Map&) override;
    void postProcessSidedefSpecial(Sidedef*, const std::string& midtex) override;
    void animateSurfaces(void) override {};
    void checkImpact(Mobj*) override {}; // nothing in doom
    void translateLineFlags(unsigned int*, LineActivation*) override {};
    void applySectorMovementSpecial(Mobj*, int) override {};
    void verticalDoor(Door*) override;
    void moveFloor(Floor*) override;
    void moveCeiling(Ceiling*) override;
    // virtual void tBuildPillar(pillarT *) {};
    void platRaise(Plat*) override;
    int evTeleport(short, int, Linedef*, int, Mobj*, int) override;
    void playerThrust(Player* player, Angle angle, Fixed move) override;
    void buildMobjhingIdList(void) override {};
    void addMobjhingId(Mobj*, short) override {};
    void removeMobjhingId(Mobj*) override {};
    void iterateSpechit(Mobj*, Fixed, Fixed) override;
    int pointOnSide(Fixed, Fixed, const Node& node) override;
    int pointOnLineSide(Fixed x, Fixed y, const Linedef& line) override;
    int pointOnDivlineSide(Fixed x, Fixed y, const Divline& line) override;
};

}