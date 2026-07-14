#include "mapinfo_manager.hpp"
#include "doom/defs.hpp"
#include "doom/fixed.hpp"
#include "doom/game.hpp"
#include "doom/mapinfo/doom/parser.hpp"
#include "doom/skill_info.hpp"
#include "doom/type.hpp"
#include "spdlog/spdlog.h"
#include "utils.hpp"
#include "wad_manager.hpp"
#include <cctype>
#include <charconv>
#include <format>

#ifdef _WIN32
#define stricmp _stricmp
#else
#define stricmp strcasecmp
#endif
namespace doom {

void MapInfoManager::updateMapInfo() {
    updateDoomMapInfo();
    updateUMapInfo();

    flags = getMapFlags();
    gravity = getGravity();
    air_control = getAirControl();
    // This formula is based on 256 -> 65536 (no friction) and 65536 -> 0xe800 (normal friction)
    air_friction = air_control > 256 ? 65560 - Fixed::mul(air_control, 6168) : FRACUNIT;
}

void MapInfoManager::updateDoomMapInfo() {
    m_doomCurrentMap = getDoomMapEntry(m_game->m_map.m_mapNum);

    if (m_doomCurrentMap && m_doomCurrentMap->cluster) {
        m_doomCurrentCluster = getDoomClusterEntry(m_doomCurrentMap->cluster);
    } else {
        m_doomCurrentCluster = nullptr;
    }
}

void MapInfoManager::updateUMapInfo() {
    m_uCurrentMap = getUMapEntry(m_game->m_map.m_episode, m_game->m_map.m_mapNum);
}

DoomMapInfoMap* MapInfoManager::getDoomMapEntry(int id) {
    for (auto& map : m_doomMapInfo.m_maps) {
        if (id == map.level_num) return &map;
    }
    return nullptr;
}

DoomMapInfoCluster* MapInfoManager::getDoomClusterEntry(int id) {
    for (auto& c : m_doomMapInfo.m_clusters) {
        if (id == c.id) return &c;
    }
    return nullptr;
}

MapEntry* MapInfoManager::getUMapEntry(int episode, int map) {
    char lumpname[9];

    std::string mapName = WadManager::get()->getGameMode() == doom::commercial ? std::format("MAP{:02d}", map)
                                                                               : std::format("E{}M{}", episode, map);

    snprintf(lumpname, sizeof(lumpname), "%s", mapName.c_str());

    for (auto& map : m_uMaps)
        if (!stricmp(lumpname, map.mapname)) return &map;

    return nullptr;
}

MapInfoFlags MapInfoManager::getMapFlags() {
    MapInfoFlags flags;

    if (doomMapFlags(flags)) return flags;

    // if (dsda_HexenMapFlags(&flags))
    //     return flags;

    if (uMapFlags(flags)) return flags;

    legacyMapFlags(flags);

    return flags;
}

bool MapInfoManager::doomMapFlags(MapInfoFlags& flags) {
    if (!m_doomCurrentMap) return false;

    flags = m_doomCurrentMap->flags;

    return true;
}

bool MapInfoManager::uMapFlags(MapInfoFlags& flags) {
    return false;
}

bool MapInfoManager::legacyMapFlags(MapInfoFlags& flags) {
    flags = MI_INTERMISSION | MI_ACTIVATE_OWN_DEATH_SPECIALS | MI_LAX_MONSTER_ACTIVATION |
        MI_MISSILES_ACTIVATE_IMPACT_LINES | MI_SHOW_AUTHOR;

    return true;
}

static int pow10[8] = {
    10,
    100,
    1000,
    10000,
    100000,
    1000000,
    10000000,
    100000000,
};

// Scanning a float is a lossy process, so we must go directly from string to fixed
Fixed stringToFixed(const char* x) {
    bool negative;
    Fixed result;
    char frac[9] = {0};

    if (!x) return 0;

    result = 0;

    sscanf(x, "%d.%8s", (int*)&result, frac);
    negative = (x && x[0] == '-');
    result = abs(result);
    result.m_value <<= FRACBITS;

    if (frac[0]) result += (Fixed)((int64_t)atoi(frac) * FRACUNIT / pow10[strlen(frac) - 1]);

    return negative ? Fixed(-result) : result;
}

Fixed MapInfoManager::getGravity() {
    Fixed gravity;

    if (doomGravity(gravity)) return gravity;

    // if (dsda_HexenGravity(&Gravity))
    //     return Gravity;

    if (uGravity(gravity)) return gravity;

    legacyGravity(gravity);

    return gravity;
}

bool MapInfoManager::doomGravity(Fixed& gravity) {
    if (!m_doomCurrentMap || !m_doomCurrentMap->gravity) return false;

    gravity = stringToFixed(m_doomCurrentMap->gravity) / 800;

    return true;
}

bool MapInfoManager::uGravity(Fixed& gravity) {
    return false;
}

bool MapInfoManager::legacyGravity(Fixed& gravity) {
    gravity = FRACUNIT;
    return true;
}

Fixed MapInfoManager::getAirControl() {
    Fixed airControl;

    if (doomAirControl(airControl)) return airControl;

    // if (dsda_HexenAirControl(&airControl))
    //     return airControl;

    if (uAirControl(airControl)) return airControl;

    legacyAirControl(airControl);

    return airControl;
}

bool MapInfoManager::doomAirControl(Fixed& airControl) {
    if (!m_doomCurrentMap || !m_doomCurrentMap->air_control) return false;

    airControl = stringToFixed(m_doomCurrentMap->air_control);

    return true;
}

bool MapInfoManager::uAirControl(Fixed& airControl) {
    return false;
}

bool MapInfoManager::legacyAirControl(Fixed& airControl) {
    // *air_control = dsda_AllowJumping() ? (FRACUNIT >> 8) : 0;
    airControl = 0;
    return true;
}

static void err(const char* fmt, ...) {
    char errmsg[2048];
    va_list argptr;
    va_start(argptr, fmt);
    vsnprintf(errmsg, sizeof(errmsg), fmt, argptr);
    va_end(argptr);
    spdlog::error("{}", errmsg);
    abort();
}

void MapInfoManager::loadDoomMapInfo() {
    if (!WadManager::get()->getWadPreferences().m_mapInfo) return;
    auto data = WadManager::get()->getLumpData("MAPINFO");
    if (data.empty()) return;
    MapInfoParser parser(m_game);
    m_doomMapInfo = parser.parseDoomMapInfo((unsigned char*)data.data(), data.size(), err);
}

void MapInfoManager::loadUMapInfo() {
    if (WadManager::get()->getWadPreferences().m_mapInfo) return;
    auto data = WadManager::get()->getLumpData("UMAPINFO");
    if (data.empty()) return;
    UMapInfoParser parser(m_game);
    m_uMaps = parser.parseUMapInfo((unsigned char*)data.data(), data.size(), err);
}

static void copyFactor(Fixed& dest, const char* source) {
    // We will compute integers with these,
    // and common human values (i.e., not powers of 2) are rounded down.
    // Add 1 (= 1/2^16) to yield expected results.
    // Otherwise, 0.2 * 15 would be 2 instead of 3.

    if (source) dest = stringToFixed(source) + 1;
}

void MapInfoManager::copySkillInfo(int i, const DoomMapInfoSkill& info) {
    auto& info2 = m_game->m_skillInfos[i];
    info2 = SkillInfo();

    copyFactor(info2.ammo_factor, info.ammo_factor);
    copyFactor(info2.damage_factor, info.damage_factor);
    copyFactor(info2.armor_factor, info.armor_factor);
    copyFactor(info2.health_factor, info.health_factor);
    copyFactor(info2.monster_health_factor, info.monster_health_factor);
    copyFactor(info2.friend_health_factor, info.friend_health_factor);

    info2.respawn_time = info.respawn_time;
    info2.spawn_filter = info.spawn_filter;
    info2.key = info.key;

    if (info.must_confirm) info2.must_confirm = strdup(info.must_confirm);

    if (info.name) info2.name = strdup(info.name);

    if (info.pic_name) info2.pic_name = strdup(info.pic_name);

    // if (info.text_color)
    //     info2.text_color = dsda_ColorNameToIndex(info.text_color);

    info2.flags = info.flags;
}

wad::Map* MapInfoManager::nameToMap(std::string_view name) {
    wad::Map* res = doomNameToMap(name);
    if (res) return res;
    res = legacyNameToMap(name);
    return res;
}

wad::Map* MapInfoManager::doomNameToMap(std::string_view name) {
    if (!m_doomMapInfo.loaded) return nullptr;

    for (auto& map : m_doomMapInfo.m_maps) {
        if (!utils::icompare(map.lump_name, name)) {
            return WadManager::get()->getMap(1, map.level_num);
        }
    }

    return nullptr;
}

wad::Map* MapInfoManager::legacyNameToMap(std::string_view name) {
    if (name.length() > 8) return nullptr;

    if (WadManager::get()->getGameMode() != commercial) {
        if (std::toupper(name[0]) != 'E' || std::toupper(name[2]) != 'M') return nullptr;

        int episode, map;
        name.remove_prefix(1);
        auto res = std::from_chars(name.data(), name.data() + name.size(), episode);
        if (res.ec != std::errc()) return nullptr;
        name.remove_prefix(2);
        res = std::from_chars(name.data(), name.data() + name.size(), map);
        if (res.ec != std::errc()) return nullptr;

        return WadManager::get()->getMap(episode, map);
    }

    if (std::toupper(name[0]) != 'M' || std::toupper(name[1]) != 'A' || std::toupper(name[2]) != 'P') return nullptr;

    int map;
    name.remove_prefix(3);
    auto res = std::from_chars(name.data(), name.data() + name.size(), map);
    if (res.ec != std::errc()) return nullptr;

    return WadManager::get()->getMap(1, map);
}

void MapInfoManager::addCustomEpisodes() {
    if (!m_doomMapInfo.loaded) return;

    // TODO: umapinfo edits episodes while parsing the lump,
    // so we add the originals before loading info lumps,
    // but we want to validate existence in the scope of mapinfo,
    // so we start from scratch again...
    m_game->m_episodes.clear();

    if (!m_doomMapInfo.episodes_cleared) m_game->addOriginalEpisodes();

    for (auto& episode : m_doomMapInfo.m_episodes)
        m_game->addEpisode(episode.map_lump, episode.name, episode.pic_name, episode.key, false);
}

wad::Map* MapInfoManager::nextMap() {
    wad::Map* res = doomNextMap();
    if (res) return res;
    res = legacyNextMap();
    return res;
}

wad::Map* MapInfoManager::prevMap() {
    wad::Map* res = doomPrevMap();
    if (res) return res;
    res = legacyPrevMap();
    return res;
}

DoomMapInfoMap* MapInfoManager::getDoomMapEntryByName(std::string_view name) {
    for (auto& map : m_doomMapInfo.m_maps) {
        if (utils::icompare(map.lump_name, name)) return &map;
    }
    return nullptr;
}

wad::Map* MapInfoManager::doomNextMap() {
    if (!m_doomCurrentMap) return nullptr;
    DoomMapInfoMap* entry = nullptr;
    const char* next = nullptr;

    if (m_doomCurrentMap->secret_next.map) next = m_doomCurrentMap->secret_next.map;

    if (!next) next = m_doomCurrentMap->next.map;

    if (next) entry = getDoomMapEntryByName(next);

    if (!entry) return doomFirstMap();

    return WadManager::get()->getMap(1, entry->level_num);
}

wad::Map* MapInfoManager::uNextMap() {
    if (!m_uCurrentMap) return nullptr;

    const char* name = nullptr;

    if (m_uCurrentMap->nextsecret[0])
        name = m_uCurrentMap->nextsecret;
    else if (m_uCurrentMap->nextmap[0])
        name = m_uCurrentMap->nextmap;
    else if (m_uCurrentMap->endpic[0] && m_uCurrentMap->endpic[0] != '-') {
        return WadManager::get()->getMap(1, 1);
    }

    if (name) return nameToMap(name);

    return nullptr;
}

wad::Map* MapInfoManager::legacyNextMap() {
    static byte doom2_next[33] = {2,  3,  4,  5,  6,  7,  8,  9,  10, 11, 12, 13, 14, 15, 31, 17, 18,
                                  19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 1,  32, 16, 3};
    static byte doom_next[4][9] = {{12, 13, 19, 15, 16, 17, 18, 21, 14},
                                   {22, 23, 24, 25, 29, 27, 28, 31, 26},
                                   {32, 33, 34, 35, 36, 39, 38, 41, 37},
                                   {42, 49, 44, 45, 46, 47, 48, 11, 43}};
    static byte heretic_next[6][9] = {
        {12, 13, 14, 15, 16, 19, 18, 21, 17},
        {22, 23, 24, 29, 26, 27, 28, 31, 25},
        {32, 33, 34, 39, 36, 37, 38, 41, 35},
        {42, 43, 44, 49, 46, 47, 48, 51, 45},
        {52, 53, 59, 55, 56, 57, 58, 61, 54},
        {62, 63, 11, 11, 11, 11, 11, 11, 11}, // E6M4-E6M9 shouldn't be accessible
    };

    // next arrays are 0-based, unlike gameepisode and gamemap
    int episode = m_game->m_map.m_episode - 1;
    int map = m_game->m_map.m_mapNum - 1;

    GameMode gamemode = WadManager::get()->getGameMode();

    if (m_game->isHeretic()) {
        int next;

        if (gamemode == shareware) heretic_next[0][7] = 11;

        if (gamemode == registered) heretic_next[2][7] = 11;

        next = heretic_next[between(0, 5, episode)][between(0, 8, map)];
        episode = next / 10;
        map = next % 10;
    } else if (gamemode == commercial) {
        // secret level
        doom2_next[14] = (/*haswolflevels ? 31 :*/ 16);

        // if (bfgedition && allow_incompatibility) {
        //     if (gamemission == pack_nerve) {
        //         doom2_next[3] = 9;
        //         doom2_next[7] = 1;
        //         doom2_next[8] = 5;
        //     } else
        //         doom2_next[1] = 33;
        // }

        episode = 1;
        map = doom2_next[between(0, 32, map)];
    } else {
        int next;

        // shareware doom has only episode 1
        doom_next[0][7] = (gamemode == shareware ? 11 : 21);

        doom_next[2][7] = // the fourth episode for pre-ultimate complevels is not allowed
            ((gamemode == registered) || (m_game->m_compLevel < ultdoom_compatibility) ? 11 : 41);

        next = doom_next[between(0, 3, episode)][between(0, 9, map)];
        episode = next / 10;
        map = next % 10;
    }

    return WadManager::get()->getMap(episode, map);
}

wad::Map* MapInfoManager::doomPrevMap() {
    if (!m_doomCurrentMap) return nullptr;

    for (auto& map : m_doomMapInfo.m_maps)
        if (map.secret_next.map && !stricmp(map.secret_next.map, m_doomCurrentMap->lump_name)) {
            return WadManager::get()->getMap(1, map.level_num);
        }

    for (auto& map : m_doomMapInfo.m_maps)
        if (map.next.map && !stricmp(map.next.map, m_doomCurrentMap->lump_name)) {
            return WadManager::get()->getMap(1, map.level_num);
        }

    return nullptr;
}

wad::Map* MapInfoManager::uPrevMap() {
    if (!m_uCurrentMap) return nullptr;

    for (auto& map : m_uMaps)
        if (map.nextsecret[0] && !stricmp(map.nextsecret, m_uCurrentMap->mapname)) return nameToMap(map.mapname);

    for (auto& map : m_uMaps)
        if (map.nextmap[0] && !stricmp(map.nextmap, m_uCurrentMap->mapname)) return nameToMap(map.mapname);

    return nameToMap(m_uCurrentMap->mapname);
}

wad::Map* MapInfoManager::legacyPrevMap() {
    static byte doom2_prev[33] = {1,  1,  2,  3,  4,  5,  6,  7,  8,  9,  10, 11, 12, 13, 14, 32, 16,
                                  17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 15, 31, 2};
    static byte doom_prev[4][9] = {{11, 11, 12, 19, 14, 15, 16, 17, 13},
                                   {18, 21, 22, 23, 24, 29, 26, 27, 25},
                                   {28, 31, 32, 33, 34, 35, 39, 37, 36},
                                   {38, 41, 49, 43, 44, 45, 46, 47, 42}};
    static byte heretic_prev[6][9] = {
        {11, 11, 12, 13, 14, 15, 19, 17, 16},
        {18, 21, 22, 23, 29, 25, 26, 27, 24},
        {28, 31, 32, 33, 39, 35, 36, 37, 34},
        {38, 41, 42, 43, 49, 45, 46, 47, 44},
        {48, 51, 52, 59, 54, 55, 56, 57, 53},
        {58, 61, 62, 63, 63, 63, 63, 63, 63}, // E6M4-E6M9 shouldn't be accessible
    };

    int episode = m_game->m_map.m_episode - 1;
    int map = m_game->m_map.m_mapNum - 1;

    GameMode gamemode = WadManager::get()->getGameMode();

    if (m_game->isHeretic()) {
        int prev;

        prev = heretic_prev[between(0, 5, episode)][between(0, 8, map)];
        episode = prev / 10;
        map = prev % 10;
    } else if (gamemode == commercial) {
        // secret level
        doom2_prev[15] = (/*haswolflevels ? 32 :*/ 15);

        // if (bfgedition && allow_incompatibility) {
        //     if (gamemission == pack_nerve) {
        //         doom2_prev[4] = 9;
        //         doom2_prev[8] = 4;
        //     } else
        //         doom2_prev[2] = 33;
        // }

        episode = 1;
        map = doom2_prev[between(0, 32, map)];
    } else {
        int prev;

        prev = doom_prev[between(0, 3, episode)][between(0, 9, map)];
        episode = prev / 10;
        map = prev % 10;
    }

    return WadManager::get()->getMap(episode, map);
}

wad::Map* MapInfoManager::doomFirstMap() {
    if (!m_doomMapInfo.loaded) return nullptr;

    if (!m_game->m_episodes.empty()) {
        return m_game->m_episodes.front().m_map;
    }
    return WadManager::get()->getMap(1, 1);
}

const char* MapInfoManager::getBorderTexture() {
    const char* out;

    if (doomBorderTexture(out)) return out;
    legacyBorderTexture(out);

    return out;
}

bool MapInfoManager::doomBorderTexture(const char*& out) {
    if (!m_doomCurrentMap || !m_doomCurrentMap->border_texture) return false;
    out = m_doomCurrentMap->border_texture;
    return true;
}

bool MapInfoManager::legacyBorderTexture(const char*& out) {
    out = m_game->isHeretic() ? "FLOOR30" : WadManager::get()->getGameMode() == commercial ? "GRNROCK" : "FLOOR7_2";

    return true;
}

}