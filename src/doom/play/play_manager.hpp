#pragma once

#include "ankerl/unordered_dense.h"
#include "cast.hpp"
#include "doom/manager.hpp"
#include "doom/mobj.hpp"
#include "doom/specials.hpp"
#include "thinker.hpp"

#include <array>
#include <memory>
#include <vector>

namespace doom {

class Plat;
class Ceiling;

class PlayManager : Manager {
public:
    PlayManager(Game* game)
        : Manager(game) {}

    // P_Ticker
    void tick() override;

    template <typename MobjT = Mobj> std::shared_ptr<MobjT> spawnMobj(Fixed x, Fixed y, Fixed z, MobjType type) {
        auto mobj = std::make_shared<MobjT>(m_game);
        spawnMobj(cast<Mobj>(mobj), x, y, z, type);
        return mobj;
    }
    std::shared_ptr<Mobj> spawnMapThing(const Thing& thing);

    void removeMobj(std::shared_ptr<Mobj> mobj);
    void spawnBlood(Fixed x, Fixed y, Fixed z, int damage, Mobj* bleeder);
    void bloodSplatter(Fixed x, Fixed y, Fixed z, Mobj* originator);
    void addThinker(std::shared_ptr<Thinker> thinker);
    void updateThinkerClass(std::shared_ptr<Thinker> thinker);
    void removeThinker(std::shared_ptr<Thinker> thinker);
    void appendSpecHit(Linedef* linedef) { m_specHits.push_back(linedef); }
    void startButton(Linedef* linedef, ButtonWhere where, LumpTexture* sw, int time);
    void changeSwitchTexture(Linedef* line, int useAgain);
    void spawnPuff(Fixed x, Fixed y, Fixed z);
    void removeActivePlat(Plat* plat);
    void removeActiveCeiling(Ceiling* ceiling);
    void activateInStasis(int tag);
    void spawnElevator(Sector* sec, Linedef* line, ElevatorType type, Fixed speed, Fixed height);
    void addControlFloorScroller(Fixed dx, Fixed dy, int control, int affectee, int accel, int flags);
    void addControlCeilingScroller(Fixed dx, Fixed dy, int control, int affectee, int accel, int flags);
    void addControlFloorCarryScroller(Fixed dx, Fixed dy, int control, int affectee, int accel, int flags);
    void addControlSideScroller(Fixed dx, Fixed dy, int control, int affectee, int accel, int flags);
    void addWallScroller(Fixed dx, Fixed dy, const Linedef* l, int control, int accel);
    void addSideScroller(Fixed dx, Fixed dy, int affectee, int flags);
    void buildMobjThingIDList();
    void clearNonGeneralizedSectorSpecial(Sector* sector);
    void spawnFireFlicker(Sector* sector);
    void spawnLightFlash(Sector* sector);
    void spawnStrobeFlash(Sector* sector, int fastOrSlow, int inSync);
    void spawnGlowingLight(Sector* sector);
    void addSectorSecret(Sector* sector);
    void addMobjSecret(Mobj* mobj);
    void spawnDoorCloseIn30(Sector* sec);
    void spawnDoorRaiseIn5Mins(Sector* sec);

    PlaneMoveResult moveFloorPlane(Sector* sector, Fixed speed, Fixed dest, int crush, int direction, bool hexencrush);
    PlaneMoveResult moveCeilingPlane(Sector* sector, Fixed speed, Fixed dest, int crush, int direction, bool hexencrush);

    int verticalDoor(Linedef* line, Mobj* thing);
    int doDoor(Linedef* line, DoorType type);
    int doPlat(Linedef* line, PlatType type, int amount);
    int stopPlat(Linedef* line);
    int doFloor(Linedef* line, FloorMoveType type);
    int doCeiling(Linedef* line, CeilingType type);
    int doLockedDoor(Linedef* line, DoorType type, Mobj* thing);
    int doElevator(Linedef* line, ElevatorType type);
    int activateInStasisCeiling(int tag);
    int buildStairs(Linedef* line, StairType type);
    int spawnDonut(Sector* sector, Linedef* line, Fixed pillarspeed, Fixed slimespeed);
    int doDonut(Linedef* line);
    int doGenFloor(Linedef* line);
    int doGenCeiling(Linedef* line);
    int doGenLockedDoor(Linedef* line);
    int ceilingCrushStop(Linedef* line);
    int doGenDoor(Linedef* line);
    int doGenLift(Linedef* line);
    int doGenStairs(Linedef* line);
    int doGenCrusher(Linedef* line);
    int teleportToDestination(Mobj* destination, Linedef* line, Mobj* thing, int flags);
    int lightTurnOn(Linedef* line, int bright);
    int lightTurnOnPartway(Linedef* line, Fixed level);
    int findMinSurroundingLight(Sector* sector, int max);
    int startLightStrobing(Linedef* line);
    int turnTagLightsOff(Linedef* line);
    int doChange(Linedef* line, TextureChange changetype, int tag);
    int silentLineTeleport(Linedef* line, int side, Mobj* thing, int tag, bool reverse);

    bool useSpecialLine(Mobj* thing, Linedef* line, int side, bool bossaction);
    bool checkTag(Linedef* line);
    bool isTwoSided(Linedef* line);
    bool ceilingActive(const Sector* sector) const;
    bool floorActive(const Sector* sector) const;
    bool planeActive(const Sector* sector) const { return sector->m_ceilingdata != nullptr || sector->m_floordata != nullptr; }
    bool lightingActive(const Sector* sector) const { return sector->m_lightingdata != nullptr; }
    bool canUnlockGenDoor(Linedef* line, Player* player);

    Sector* getNextSector(Linedef* line, Sector* sec);
    Sector* findModelFloorSector(Fixed floordestheight, Sector* sector);
    Sector* findModelCeilingSector(Fixed ceildeshheight, Sector* sector);
    Sidedef* getSide(Linedef* line, int side);

    Fixed findLowestCeilingSurrounding(Sector* sec);
    Fixed findLowestFloorSurrounding(Sector* sec);
    Fixed findHighestFloorSurrounding(Sector* sec);
    Fixed findHighestCeilingSurrounding(Sector* sec);
    Fixed findNextHighestFloor(Sector* sec, int currentheight);
    Fixed findNextLowestFloor(Sector* sec, int currentheight);
    Fixed findNextHighestCeiling(Sector* sec, int currentheight);
    Fixed findNextLowestCeiling(Sector* sec, int currentheight);
    Fixed findShortestTextureAround(Sector* sec);
    Fixed findShortestUpperAround(Sector* sec);

    Mobj* teleportDestination(short tid, int tag);

    std::vector<Sector*> findGenLinSectors(TriggerKind trig, Linedef* line);
    std::vector<Mobj*>& getMobjsFromThingId(short tid);

private:
    void runThinkers();
    void cleanThinkers();
    void updateSpecials();

    MobjType findDoomedNum(short type);
    bool isTypeMatch(unsigned doomednum, int type);
    bool shouldSpawnMapThing(int options);
    bool shouldSpawnPlayer(const Thing& thing);
    void trySpawnPlayer(const Thing& thing, int player);
    void spawnPlayer(const Thing& thing, int player);

    void spawnMobj(std::shared_ptr<Mobj> mobj, Fixed x, Fixed y, Fixed z, MobjType type);

public:
    std::array<std::vector<std::shared_ptr<Thinker>>, th_all + 1> m_thinkers;
    std::vector<Thing> m_deathmatchStarts;
    std::vector<Linedef*> m_specHits;
    std::vector<Plat*> m_activePlats;
    std::vector<Ceiling*> m_activeCeilings;
    std::array<Button, MAXBUTTONS> m_buttonList;
    ankerl::unordered_dense::map<short, std::vector<Mobj*>> m_thingIdMobjs;
    size_t m_levelTime = 0;
    size_t m_totalSecrets = 0;
};

}