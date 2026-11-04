#pragma once

#include "doom/fixed.hpp"
#include "doom/mapinfo/doom/parser.hpp"
#include "doom/mapinfo/u/umapinfo.hpp"
#include "doom/sounds.hpp"

namespace wad {
class Map;
}

class GUIRenderer;

namespace doom {

class Game;

constexpr int WI_SHOW_NEXT_LOC = 0x01;
constexpr int WI_SHOW_NEXT_DONE = 0x02;
constexpr int WI_SHOW_NEXT_EPISODAL = 0x04;

constexpr int DC_VICTORY = 0x01;

constexpr int WD_VICTORY = 0x01;
constexpr int WD_START_FINALE = 0x02;

constexpr int MI_INTERMISSION = 0x00000001ul;
constexpr int MI_ALLOW_MONSTER_TELEFRAGS = 0x00000002ul;
constexpr int MI_ACTIVATE_OWN_DEATH_SPECIALS = 0x00000004ul;
constexpr int MI_LAX_MONSTER_ACTIVATION = 0x00000008ul;
constexpr int MI_MISSILES_ACTIVATE_IMPACT_LINES = 0x00000010ul;
constexpr int MI_FILTER_STARTS = 0x00000020ul;
constexpr int MI_ALLOW_RESPAWN = 0x00000040ul;
constexpr int MI_ALLOW_JUMP = 0x00000080ul;
constexpr int MI_ALLOW_FREE_LOOK = 0x00000100ul;
constexpr int MI_CHECK_SWITCH_RANGE = 0x00000200ul;
constexpr int MI_RESET_HEALTH = 0x00000400ul;
constexpr int MI_RESET_INVENTORY = 0x00000800ul;
constexpr int MI_USE_PLAYER_START_Z = 0x00001000ul;
constexpr int MI_VERTICAL_EXPLOSION_THRUST = 0x00002000ul;
constexpr int MI_EXPLODE_IN_3D = 0x00004000ul;
constexpr int MI_SHOW_AUTHOR = 0x00008000ul;
constexpr int MI_PASSOVER = 0x00010000ul;
constexpr int MI_EVEN_LIGHTING = 0x00020000ul;
constexpr int MI_SMOOTH_LIGHTING = 0x00040000ul;

using MapInfoFlags = uint32_t;

enum FinaleOwner {
  finale_owner_legacy,
  finale_owner_u,
  finale_owner_hexen,
  finale_owner_doom,
};

class MapInfoManager {
public:
    MapInfoManager(Game* game)
        : m_game(game) {}

    void updateMapInfo();
    void loadDoomMapInfo();
    void loadUMapInfo();
    void copySkillInfo(int i, const DoomMapInfoSkill& skill);
    void addCustomEpisodes();
    void updateLastMapInfo();
    void updateNextMapInfo();
    void prepareIntermission(int& behavior);
    void prepareFinished();
    void prepareEntering();
    int prepareFinale();
    void startFinale();
    bool finaleTicker();
    bool finaleDrawer(GUIRenderer& renderer);
    void mapName(std::string& out);
    void mapLumpName(std::string& out, int episode, int map);
    void mapMusic(MusicEnum& musicIndex, std::string& musicLump, int episode, int map);

    int showNextLocBehaviour();

    bool skipDrawShowNextLoc();

    wad::Map* nameToMap(std::string_view name);
    DoomMapInfo& getDoomMapInfo() { return m_doomMapInfo; }
    std::vector<MapEntry> getUMaps() { return m_uMaps; }

    wad::Map* nextMap();
    wad::Map* prevMap();

    const char* getBorderTexture();
    const char* getEnterPic();
    const char* getExitPic();

    LumpTexture getSkyTexture();

private:
    void updateDoomMapInfo();
    void updateUMapInfo();

    DoomMapInfoMap* getDoomMapEntry(int id);
    DoomMapInfoMap* getDoomMapEntryByName(std::string_view name);
    DoomMapInfoCluster* getDoomClusterEntry(int id);

    MapEntry* getUMapEntry(int episode, int map);

    MapInfoFlags getMapFlags();
    bool doomMapFlags(MapInfoFlags& flags);
    bool uMapFlags(MapInfoFlags& flags);
    bool legacyMapFlags(MapInfoFlags& flags);

    Fixed getGravity();
    bool doomGravity(Fixed& gravity);
    bool uGravity(Fixed& gravity);
    bool legacyGravity(Fixed& gravity);

    Fixed getAirControl();
    bool doomAirControl(Fixed& airControl);
    bool uAirControl(Fixed& airControl);
    bool legacyAirControl(Fixed& airControl);

    bool doomBorderTexture(const char*& out);
    bool legacyBorderTexture(const char*& out);

    bool doomEnterPic(const char*& out);
    bool uEnterPic(const char*& out);
    bool legacyEnterPic(const char*& out);

    bool doomExitPic(const char*& out);
    bool uExitPic(const char*& out);
    bool legacyExitPic(const char*& out);

    bool doomPrepareIntermission(int& behavior);    
    bool uPrepareIntermission(int& behavior);    
    bool legacyPrepareIntermission(int& behavior);    

    bool doomShowNextLocBehaviour(int& behavior);
    bool uShowNextLocBehaviour(int& behavior);
    bool legacyShowNextLocBehaviour(int& behavior);

    bool doomSkipDrawShowNextLoc(bool& skip);
    bool uSkipDrawShowNextLoc(bool& skip);
    bool legacySkipDrawShowNextLoc(bool& skip);

    bool doomPrepareFinished();
    bool uPrepareFinished();
    bool legacyPrepareFinished();

    bool doomPrepareEntering();
    bool uPrepareEntering();
    bool legacyPrepareEntering();

    bool doomPrepareFinale(int& behavior);
    bool uPrepareFinale(int& behavior);
    bool legacyPrepareFinale(int& behavior);

    bool doomStartFinale();
    bool uStartFinale();

    bool doomMapName(std::string& out);
    bool uMapName(std::string& out);
    bool legacyMapName(std::string& out);

    bool doomMapLumpName(std::string& out, int episode, int map);
    bool legacyMapLumpName(std::string& out, int episode, int map);

    bool doomMapMusic(MusicEnum& musicIndex, std::string& musicLump, int episode, int map);
    bool uMapMusic(MusicEnum& musicIndex, std::string& musicLump, int episode, int map);
    bool legacyMapMusic(MusicEnum& musicIndex, std::string& musicLump, int episode, int map);
    
    bool doomSkyTexture(LumpTexture& out);
    bool uSkyTexture(LumpTexture& out);
    bool legacySkyTexture(LumpTexture& out);

    wad::Map* doomNameToMap(std::string_view name);
    wad::Map* legacyNameToMap(std::string_view name);

    wad::Map* doomNextMap();
    wad::Map* uNextMap();
    wad::Map* legacyNextMap();

    wad::Map* doomPrevMap();
    wad::Map* uPrevMap();
    wad::Map* legacyPrevMap();

    wad::Map* doomFirstMap();

    void legacyParTime(int& partime, bool& modified);

public:
    Fixed gravity = 0;
    Fixed air_control = 0;
    Fixed air_friction = 0;
    int default_colormap = 0;
    MapInfoFlags flags = 0;

    DoomMapInfo m_doomMapInfo;
    DoomMapInfoMap* m_doomCurrentMap = nullptr;
    DoomMapInfoCluster* m_doomCurrentCluster = nullptr;
    DoomMapInfoMap* m_doomNextMap = nullptr;
    DoomMapInfoCluster* m_doomNextCluster = nullptr;
    DoomMapInfoMap* m_doomLastMap = nullptr;
    DoomMapInfoCluster* m_doomLastCluster = nullptr;
    const DoomMapInfoMapNext* m_doomEndData = nullptr;
    FinaleOwner m_finaleOwner = finale_owner_legacy;

    std::vector<MapEntry> m_uMaps;
    MapEntry* m_uCurrentMap = nullptr;
    MapEntry* m_uNextMap = nullptr;
    MapEntry* m_uLastMap = nullptr;

    // DOOM Par Times
    int m_pars[5][10] = {{0},
                       {0, 30, 75, 120, 90, 165, 180, 180, 30, 165},
                       {0, 90, 90, 90, 120, 90, 360, 240, 30, 170},
                       {0, 90, 45, 90, 150, 90, 90, 165, 30, 135},
                       // from Doom 3 BFG Edition
                       {0, 165, 255, 135, 150, 180, 390, 135, 360, 180}};

    // DOOM II Par Times
    int m_cpars[34] = {
        30,  90,  120, 120, 90,  150, 120, 120, 270, 90, //  1-10
        210, 150, 150, 150, 210, 150, 420, 150, 210, 150, // 11-20
        240, 150, 180, 150, 150, 300, 330, 420, 300, 180, // 21-30
        120, 30,  30,  30 // 31-34
    };
    bool m_dehPars = false;

    Game* m_game = nullptr;
};

}