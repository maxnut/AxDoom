#pragma once

#include "defs.hpp"
#include "doom/type.hpp"
#include "doom/info.hpp"
#include "doom/items.hpp"
#include "doom/map.hpp"
#include "doom/map_format.hpp"
#include "doom/play/play_manager.hpp"
#include "doom/random.hpp"
#include "doom/skill_info.hpp"
#include "player.hpp"
#include "wad/wad.hpp"

#include <memory>
#include <span>
#include <vector>

namespace doom {

constexpr int MAX_PLAYER_STARTS = 8;

enum class GameType {
    Doom,
    Heretic,
    Hexen,
};

class Game {
public:
    Game();

    void loadMap(const wad::Map& map);
    Subsector* pointInSubsector(Fixed x, Fixed y);

    bool hasCompatibility() const { return m_compLevel <= boom_compatibility_compatibility; }
    bool hasDemoCompatibility() const { return m_compLevel < boom_compatibility_compatibility; }
    bool hasMBFFeatures() const { return m_compLevel >= mbf_compatibility; }
    bool isMBF21() const { return m_compLevel == mbf21_compatibility; }
    bool isHeretic() const { return m_gameType == GameType::Heretic; }
    bool isHexen() const { return m_gameType == GameType::Hexen; }
    bool isRaven() const { return isHeretic() || isHexen(); }

    int boomLogicTic() const { return m_gameTic - m_boomBaseTic; }
    int trueLogicTic() const { return m_gameTic - m_trueBaseTic; }
    
public:
    PlayManager m_playManager{*this};
    std::unique_ptr<MapFormat> m_mapFormat = nullptr;

    std::vector<MobjInfo> m_mobjInfo;    
    int m_mobjTypeZero;
    std::span<State> m_states;
    std::span<const char*> m_spritenames;
    std::span<WeaponInfo> m_weaponInfo;
    GameType m_gameType = GameType::Doom;
    std::array<PlayerInfo, MAX_MAXPLAYERS> m_playerInfo;
    std::array<std::array<Thing, MAX_PLAYER_STARTS>, MAX_MAXPLAYERS> m_playerStarts;

    RNG m_rng;
    Map m_map;
    GameMode m_gameMode = indetermined;
    Mission m_mission = Mission::doom;
    SkillInfo m_skillInfo;
    CompLevel m_compLevel;
    MobjType m_mtPlayer;
    int m_gameTic = 0;
    int m_boomBaseTic = 0;
    int m_trueBaseTic = 0;
    unsigned int m_rngSeed = 1993;
    int m_demoInsurance = 0;
    int m_maxPlayers = 4;
    int m_totalLive = 0;
    int m_totalKills = 0;
    int m_totalItems = 0;
    int m_viewheight = 41 * FRACUNIT;
    int m_consolePlayer = 0;
    bool m_netGame = false;
    bool m_deathmatch = false;
    bool m_nomonsters = false;

    std::vector<Fixed> m_fineTangent;
    std::vector<Fixed> m_fineSine;
    std::vector<Angle> m_tanToAngle;

    int m_zmtMapspot = ZMT_UNDEFINED;
    int m_zmpMapspotGravity = ZMT_UNDEFINED;
    int m_zmtTeleportDest2 = ZMT_UNDEFINED;
    int m_zmtTeleportDest3 = ZMT_UNDEFINED;
    int m_zmtAmbientSound = ZMT_UNDEFINED;
};

class DoomGame : public Game {
public:
    DoomGame();
};

}