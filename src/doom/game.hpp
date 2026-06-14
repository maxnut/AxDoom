#pragma once

#include "defs.hpp"
#include "doom/camera.hpp"
#include "doom/ticcmd_builder.hpp"
#include "doom/type.hpp"
#include "doom/info.hpp"
#include "doom/items.hpp"
#include "doom/map.hpp"
#include "doom/map_format.hpp"
#include "doom/play/play_manager.hpp"
#include "doom/random.hpp"
#include "doom/skill_info.hpp"
#include "engine/core/input.hpp"
#include "player.hpp"
#include "wad/wad.hpp"

#include <ankerl/unordered_dense.h>

#include <memory>
#include <span>
#include <string>
#include <unordered_map>
#include <vector>

namespace doom {

constexpr int MAX_PLAYER_STARTS = 8;
constexpr int BASETHRESHOLD = 100;
constexpr int NUMCOLORMAPS = 32;
constexpr int INVERSECOLORMAP = 32;
constexpr int BONUSADD = 6;
constexpr int MAXCHICKENHEALTH = 30;
constexpr int MAXMORPHHEALTH = 30;

using SlopeDivFn = int(*)(unsigned int num, unsigned int den);

struct TicVars {
  Fixed frac = 0;
};

enum class GameType {
    Doom,
    Heretic,
    Hexen,
};

class Game {
public:
    Game();

    void tick(bool canMove);
    void loadMap(const wad::Map& map);
    void playerReborn(int player);
    void initSpriteDefs();
    void resetWalkcam();
    void interpolateView(Player* player, Fixed frac);
    void resetViewInterpolation();
    void checkPitch(signed int* pitch);

    Subsector* pointInSubsector(Fixed x, Fixed y);
    Sector* pointInSector(Fixed x, Fixed y) { return pointInSubsector(x, y)->sector; };

    bool allowIncompatibility() const { return !m_demoRecording && !m_demoPlayback; }
    bool hasCompatibility() const { return m_compLevel <= boom_compatibility_compatibility; }
    bool hasDemoCompatibility() const { return m_compLevel < boom_compatibility_compatibility; }
    bool hasMBFFeatures() const { return m_compLevel >= mbf_compatibility; }
    bool isMBF21() const { return m_compLevel == mbf21_compatibility; }
    bool isHeretic() const { return m_gameType == GameType::Heretic; }
    bool isHexen() const { return m_gameType == GameType::Hexen; }
    bool isRaven() const { return isHeretic() || isHexen(); }

    int boomLogicTic() const { return m_gameTic - m_boomBaseTic; }
    int trueLogicTic() const { return m_gameTic - m_trueBaseTic; }
    int getTerrainType(const std::string& flat) const;
    int getPlayerID(Player* player);

    // math
    Angle pointToAngleSlope(Fixed x1, Fixed y1, Fixed x, Fixed y, SlopeDivFn fn);
    Angle pointToAngle2(Fixed x1, Fixed y1, Fixed x, Fixed y);
    Angle pointToAngleEx(Fixed x, Fixed y);
    Angle pointToAngleEx2(Fixed x1, Fixed y1, Fixed x, Fixed y);
    
    Fixed getTimeFrac(double doomAccumulator);

private:
    bool isDoomnumAllowed(short type);
    
public:
    PlayManager m_playManager{this};
    TicCmdBuilder m_ticCmdBuilder{this};
    std::unique_ptr<MapFormat> m_mapFormat = nullptr;
    std::vector<std::shared_ptr<Mobj>> m_mobjList;

    std::vector<SpriteDef> m_spriteDefs;
    std::vector<MobjInfo> m_mobjInfo;
    std::vector<LumpTexture> m_switchList;
    int m_mobjTypeZero;
    std::span<State> m_states;
    std::span<const char*> m_spritenames;
    std::span<WeaponInfo> m_weaponInfo;
    std::span<SkillInfo> m_skillInfos;
    GameType m_gameType = GameType::Doom;
    std::array<PlayerInfo, MAX_MAXPLAYERS> m_playerInfo;
    std::array<std::array<Thing, MAX_PLAYER_STARTS>, MAX_MAXPLAYERS> m_playerStarts;
    std::array<PlayerClass, NUMCLASSES> m_playerClasses;

    RNG m_rng;
    Map m_map;
    GameMode m_gameMode = commercial;
    Mission m_mission = Mission::doom;
    SkillInfo m_skillInfo;
    CompLevel m_compLevel = CompLevel::boom_202_compatibility;
    MobjType m_mtPlayer = MT_NULL;
    MobjType m_mtBloodSplatter = MT_NULL;
    MobjType m_mtTfog = MT_NULL;
    MobjType m_mtBlood = MT_NULL;
    MobjType m_mtSkullPop = MT_NULL;
    DoorType m_doorNormal = DoorType::normal;
    int m_gameTic = 0;
    int m_boomBaseTic = 0;
    int m_trueBaseTic = 0;
    unsigned int m_rngSeed = 1993;
    int m_demoInsurance = 0;
    int m_maxPlayers = 4;
    int m_totalLive = 0;
    int m_totalKills = 0;
    int m_totalItems = 0;
    int m_viewHeight = 41 * FRACUNIT;
    int m_consolePlayer = 0;
    int m_displayPlayer = 0;
    int m_initialHealth = 100;
    int m_initialBullets = 50;
    int m_maxHealth = 100;
    int m_maxHealthBonus = 200;
    int m_maxArmor = 200;
    int m_greenArmorClass = 1;
    int m_blueArmorClass = 2;
    int m_maxSoul = 200;
    int m_soulHealth = 100;
    int m_megaHealth = 200;
    int m_godHealth = 100;
    int m_idfaArmor = 200;
    int m_idfaArmorClass = 2;
    int m_idkfaArmor = 200;
    int m_idkfaArmorClass = 2;
    int m_bfgCells = 40;
    int m_monstersInfight = 0;
    int m_variableFriction = 1;
    int m_upmove = 0;
    int m_playerBobbing = 1;
    int m_newTorch = 0;
    int m_newTorchDelta = 0;
    int m_demoVer = 0;
    int m_doorOpen = 0;
    int m_thrustFactor;
    int m_bloodSplatterShift;
    int m_bloodSplatterWeight;
    int m_jump;
    Fixed m_viewX = 0, m_viewY = 0, m_viewZ = 0;
    Angle m_viewAngle = 0, m_viewPitch = 0;
    doom::WeaponType m_wpPistol;
    doom::WeaponType m_wpFist;
    doom::WeaponType m_wpChainsaw;
    Statenum m_nullState;
    bool m_netGame = false;
    int m_deathmatch = 0;
    bool m_nomonsters = false;
    bool m_demoRecording = false;
    bool m_demoPlayback = false;
    bool m_monsterInfighting = true;
    bool m_longTics = false;
    bool m_shortTics = false;
    bool m_movementSmooth = true;
    bool m_noInterpolateView = false;
    bool m_freeAim = false;
    bool m_verticalMouseMovement = false;
    bool m_weaponRecoil = false;
    bool m_skipBlStart = false;
    std::array<int, NUMAMMO> m_maxAmmo = {200, 50, 300, 50, 0, 0};
    std::array<int, NUMAMMO> m_clipAmmo = { 10,  4,  20,  1, 0, 0};

    std::vector<Fixed> m_fineTangent;
    std::vector<Fixed> m_fineSine;
    std::vector<Angle> m_tanToAngle;
    Fixed* m_fineCosine = nullptr;

    int m_zmtMapspot = ZMT_UNDEFINED;
    int m_zmpMapspotGravity = ZMT_UNDEFINED;
    int m_zmtTeleportDest2 = ZMT_UNDEFINED;
    int m_zmtTeleportDest3 = ZMT_UNDEFINED;
    int m_zmtAmbientSound = ZMT_UNDEFINED;

    std::string m_skyFlatName;
    Camera m_walkCamera;
    TicVars m_ticVars;
    Input m_input;
    ankerl::unordered_dense::set<Sector*> m_dirtyHeightSectors;
    ankerl::unordered_dense::set<Sector*> m_dirtyOffsetSectors;
    std::function<void(Mobj*)> m_addMobjCallback = nullptr;
    std::function<void(Mobj*)> m_removeMobjCallback = nullptr;

private:
    std::unordered_map<std::string, int> m_terrainTypes;
};

class DoomGame : public Game {
public:
    DoomGame();
};

}