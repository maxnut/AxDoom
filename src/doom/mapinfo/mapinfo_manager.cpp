#include "mapinfo_manager.hpp"
#include "doom/defs.hpp"
#include "doom/fixed.hpp"
#include "doom/game.hpp"
#include "doom/mapinfo/doom/parser.hpp"
#include "doom/skill_info.hpp"
#include "doom/stat.hpp"
#include "doom/strings.hpp"
#include "doom/type.hpp"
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

    std::string mapName = utils::vanillaMapLumpName(episode, map, m_game->m_mapFormat->map99);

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
    utils::abort(errmsg);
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
            return WadManager::get()->getMap(map.lump_name);
        }
    }

    return nullptr;
}

wad::Map* MapInfoManager::legacyNameToMap(std::string_view name) {
    if (name.length() > 8) return nullptr;

    std::string lumpName;

    if (WadManager::get()->getGameMode() != commercial) {
        if (std::toupper(name[0]) != 'E' || std::toupper(name[2]) != 'M') return nullptr;

        int episode, map;
        name.remove_prefix(1);
        auto res = std::from_chars(name.data(), name.data() + name.size(), episode);
        if (res.ec != std::errc()) return nullptr;
        name.remove_prefix(2);
        res = std::from_chars(name.data(), name.data() + name.size(), map);
        if (res.ec != std::errc()) return nullptr;

        mapLumpName(lumpName, episode, map);
        return WadManager::get()->getMap(lumpName);
    }

    if (std::toupper(name[0]) != 'M' || std::toupper(name[1]) != 'A' || std::toupper(name[2]) != 'P') return nullptr;

    int map;
    name.remove_prefix(3);
    auto res = std::from_chars(name.data(), name.data() + name.size(), map);
    if (res.ec != std::errc()) return nullptr;

    mapLumpName(lumpName, 1, map);
    return WadManager::get()->getMap(lumpName);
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
    res = uNextMap();
    if (res) return res;
    res = legacyNextMap();
    return res;
}

wad::Map* MapInfoManager::prevMap() {
    wad::Map* res = doomPrevMap();
    if (res) return res;
    res = uPrevMap();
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

    return WadManager::get()->getMap(entry->lump_name);
}

wad::Map* MapInfoManager::uNextMap() {
    if (!m_uCurrentMap) return nullptr;

    const char* name = nullptr;

    if (m_uCurrentMap->nextsecret[0])
        name = m_uCurrentMap->nextsecret;
    else if (m_uCurrentMap->nextmap[0])
        name = m_uCurrentMap->nextmap;
    else if (m_uCurrentMap->endpic[0] && m_uCurrentMap->endpic[0] != '-') {
        std::string lumpName;
        mapLumpName(lumpName, 1, 1);
        return WadManager::get()->getMap(lumpName);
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

    return WadManager::get()->getMap(utils::vanillaMapLumpName(episode, map, m_game->m_mapFormat->map99));
}

wad::Map* MapInfoManager::doomPrevMap() {
    if (!m_doomCurrentMap) return nullptr;

    for (auto& map : m_doomMapInfo.m_maps)
        if (map.secret_next.map && !stricmp(map.secret_next.map, m_doomCurrentMap->lump_name)) {
            return WadManager::get()->getMap(map.lump_name);
        }

    for (auto& map : m_doomMapInfo.m_maps)
        if (map.next.map && !stricmp(map.next.map, m_doomCurrentMap->lump_name)) {
            return WadManager::get()->getMap(map.lump_name);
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

    return WadManager::get()->getMap(utils::vanillaMapLumpName(episode, map, m_game->m_mapFormat->map99));
}

wad::Map* MapInfoManager::doomFirstMap() {
    if (!m_doomMapInfo.loaded) return nullptr;

    if (!m_game->m_episodes.empty()) {
        return m_game->m_episodes.front().m_map;
    }

    return WadManager::get()->getMap(utils::vanillaMapLumpName(1, 1, m_game->m_mapFormat->map99));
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

void MapInfoManager::updateLastMapInfo() {
    m_doomLastMap = m_doomCurrentMap;
    m_doomLastCluster = m_doomCurrentCluster;
    m_doomNextMap = nullptr;
    m_doomNextCluster = nullptr;

    m_uLastMap = m_uCurrentMap;
    m_uNextMap = nullptr;
}

void MapInfoManager::updateNextMapInfo() {
    auto& iinfo = m_game->m_intermissionScreen.wminfo;

    if (m_doomEndData)
        m_doomNextMap = nullptr;
    else
        m_doomNextMap = getDoomMapEntry(iinfo.next + 1);

    if (m_doomNextMap && m_doomNextMap->cluster)
        m_doomNextCluster = getDoomClusterEntry(m_doomNextMap->cluster);
    else
        m_doomNextCluster = nullptr;

    m_uNextMap = getUMapEntry(iinfo.nextep + 1, iinfo.next + 1);
}

static DoomMapInfoMapNext s_defaultEndData = {.end = dmi_end_game_cast};

void MapInfoManager::prepareIntermission(int& behavior) {
    if (doomPrepareIntermission(behavior)) return;
    if (uPrepareIntermission(behavior)) return;
    legacyPrepareIntermission(behavior);
}

bool MapInfoManager::doomPrepareIntermission(int& behavior) {
    const DoomMapInfoMap* map = nullptr;
    const DoomMapInfoMapNext* next = nullptr;

    if (!m_doomCurrentMap) return false;

    auto& iinfo = m_game->m_intermissionScreen.wminfo;

    if (m_game->leave_data.map > 0)
        map = getDoomMapEntry(m_game->leave_data.map);
    else {
        if (m_game->m_secretExit) next = &m_doomCurrentMap->secret_next;

        if (!next || (!next->map && !next->end)) next = &m_doomCurrentMap->next;

        if (next->map) map = getDoomMapEntryByName(next->map);
    }

    if (m_doomCurrentMap->par) {
        iinfo.partime = m_doomCurrentMap->par * TICRATE;
        iinfo.modified_partime = true;
    }

    if (map) {
        iinfo.next = map->level_num - 1;
        iinfo.nextep = 0;
    } else {
        iinfo.next = 0;
        iinfo.nextep = 0;
    }

    // TODO: this should happen somewhere else
    if (iinfo.nextep != iinfo.epsd) {
        int i;

        for (i = 0; i < m_game->m_maxPlayers; i++) {
            if (!m_game->m_playerInfo[i].m_inGame) continue;
            m_game->m_players[i].didsecret = false;
        }
    }

    iinfo.didsecret = m_game->m_players[m_game->m_consolePlayer].didsecret;

    if (!map) {
        m_doomEndData = next;

        if (!m_doomEndData->end_pic && !m_doomEndData->end) m_doomEndData = &s_defaultEndData;
    } else
        m_doomEndData = nullptr;

    behavior = 0;

    return true;
}

bool MapInfoManager::uPrepareIntermission(int& behavior) {
    const char* next = "";

    if (!m_uCurrentMap) return false;

    auto& iinfo = m_game->m_intermissionScreen.wminfo;

    if (m_uCurrentMap->endpic[0] && strcmp(m_uCurrentMap->endpic, "-") != 0 && m_uCurrentMap->nointermission) {
        behavior = DC_VICTORY;

        return true;
    }

    iinfo.partime = m_uCurrentMap->partime;
    iinfo.modified_partime = true;

    // if (!iinfo.partime) {
    //     extern void dsda_LegacyParTime(int* partime, dboolean* modified);

    //     dsda_LegacyParTime(&iinfo.fake_partime, &iinfo.modified_partime);
    // }

    if (m_game->m_mapFormat->zdoom && m_game->leave_data.map > 0) {
        utils::abort("UMAPINFO maps are incompatible with this exit (use MAPINFO)");
    }

    if (m_game->m_secretExit) next = m_uCurrentMap->nextsecret;

    if (next[0] == 0) next = m_uCurrentMap->nextmap;

    if (next[0]) {
        auto map = nameToMap(next);
        iinfo.nextep = map->getEpisode();
        iinfo.next = map->getMapNumber();

        iinfo.nextep--;
        iinfo.next--;

        if (iinfo.nextep != iinfo.epsd) {
            for (size_t i = 0; i < m_game->m_maxPlayers; i++) {
                if (!m_game->m_playerInfo[i].m_inGame) continue;
                m_game->m_players[i].didsecret = false;
            }
        }

        iinfo.didsecret = m_game->m_players[m_game->m_consolePlayer].didsecret;

        behavior = 0;

        return true;
    }

    return false;
}

bool MapInfoManager::legacyPrepareIntermission(int& behavior) {
    GameMode gamemode = WadManager::get()->getGameMode();
    Mission gamemission = WadManager::get()->getMission();
    int gamemap = m_game->m_map.m_mapNum;
    int gameepisode = m_game->m_map.m_episode;
    auto& iinfo = m_game->m_intermissionScreen.wminfo;

    if (gamemode != commercial) {
        if (gamemap == 9) {
            int i;

            for (size_t i = 0; i < m_game->m_maxPlayers; i++) {
                if (!m_game->m_playerInfo[i].m_inGame) continue;
                m_game->m_players[i].didsecret = false;
            }
        }
    }

    iinfo.didsecret = m_game->m_players[m_game->m_consolePlayer].didsecret;

    // iinfo.next is 0 biased, unlike gamemap
    if (gamemode == commercial) {
        if (m_game->m_secretExit) switch (gamemap) {
            case 15:
                iinfo.next = 30;
                break;
            case 31:
                iinfo.next = 31;
                break;
            case 2:
                // if (bfgedition && m_game->allowIncompatibility()) iinfo.next = 32;
                break;
            case 4:
                if (gamemission == Mission::pack_nerve && m_game->allowIncompatibility()) iinfo.next = 8;
                break;
            }
        else
            switch (gamemap) {
            case 31:
            case 32:
                iinfo.next = 15;
                break;
            case 33:
                // if (bfgedition && m_game->allowIncompatibility()) {
                //     iinfo.next = 2;
                //     break;
                // }
                // fallthrough
            default:
                iinfo.next = gamemap;
            }

        if (gamemission == Mission::pack_nerve && m_game->allowIncompatibility() && gamemap == 9) iinfo.next = 4;
    } else {
        if (m_game->m_secretExit)
            iinfo.next = 8; // go to secret level
        else if (gamemap == 9) {
            // returning from secret level
            if (m_game->isHeretic()) {
                static int after_secret[5] = {6, 4, 4, 4, 3};
                iinfo.next = after_secret[gameepisode - 1];
            } else
                switch (gameepisode) {
                case 1:
                    iinfo.next = 3;
                    break;
                case 2:
                    iinfo.next = 5;
                    break;
                case 3:
                    iinfo.next = 6;
                    break;
                case 4:
                    iinfo.next = 2;
                    break;
                }
        } else
            iinfo.next = gamemap; // go to next level
    }

    legacyParTime(iinfo.partime, iinfo.modified_partime);

    if (m_game->m_mapFormat->zdoom)
        if (m_game->leave_data.map > 0) iinfo.next = m_game->leave_data.map - 1;

    behavior = 0;

    return true;
}

void MapInfoManager::legacyParTime(int& partime, bool& modified) {
    GameMode gamemode = WadManager::get()->getGameMode();
    int gamemap = m_game->m_map.m_mapNum;
    int gameepisode = m_game->m_map.m_episode;

    if (gamemode == commercial) {
        if (gamemap >= 1 && gamemap <= 34) {
            partime = TICRATE * m_cpars[gamemap - 1];
            // modified = deh_pars;
            modified = false;
        }
    } else {
        if (gameepisode >= 1 && gameepisode <= 4 && gamemap >= 1 && gamemap <= 9) {
            partime = TICRATE * m_pars[gameepisode][gamemap];
            // modified = deh_pars;
            modified = false;
        }
    }
}

const char* MapInfoManager::getEnterPic() {
    const char* out;
    if (doomEnterPic(out)) return out;
    if (uEnterPic(out)) return out;
    legacyEnterPic(out);
    return out;
}

const char* MapInfoManager::getExitPic() {
    const char* out;
    if (doomExitPic(out)) return out;
    if (uExitPic(out)) return out;
    legacyExitPic(out);
    return out;
}

bool MapInfoManager::doomEnterPic(const char*& out) {
    if (!m_doomCurrentMap || !m_doomCurrentMap->enter_pic) return false;
    out = m_doomCurrentMap->enter_pic;
    return true;
}

bool MapInfoManager::uEnterPic(const char*& out) {
    if (!m_uCurrentMap || !m_uCurrentMap->enterpic[0]) return false;
    out = m_uCurrentMap->enterpic;
    return true;
}

bool MapInfoManager::legacyEnterPic(const char*& out) {
    out = nullptr;
    return true;
}

bool MapInfoManager::doomExitPic(const char*& out) {
    if (!m_doomCurrentMap || !m_doomCurrentMap->exit_pic) return false;
    out = m_doomCurrentMap->exit_pic;
    return true;
}

bool MapInfoManager::uExitPic(const char*& out) {
    if (!m_uCurrentMap || !m_uCurrentMap->exitpic[0]) return false;
    out = m_uCurrentMap->exitpic;
    return true;
}

bool MapInfoManager::legacyExitPic(const char*& out) {
    out = nullptr;
    return true;
}

int MapInfoManager::showNextLocBehaviour() {
    int behavior;
    if (doomShowNextLocBehaviour(behavior)) return behavior;
    if (uShowNextLocBehaviour(behavior)) return behavior;
    legacyShowNextLocBehaviour(behavior);
    return behavior;
}

bool MapInfoManager::skipDrawShowNextLoc() {
    bool skip;
    if (doomSkipDrawShowNextLoc(skip)) return skip;
    if (uSkipDrawShowNextLoc(skip)) return skip;
    legacySkipDrawShowNextLoc(skip);
    return skip;
}

bool MapInfoManager::doomShowNextLocBehaviour(int& behavior) {
    if (!m_doomCurrentMap) return false;

    if (m_doomEndData)
        behavior = WI_SHOW_NEXT_DONE;
    else
        behavior = WI_SHOW_NEXT_LOC | WI_SHOW_NEXT_EPISODAL;

    return true;
}

bool MapInfoManager::uShowNextLocBehaviour(int& behavior) {
    if (!m_uCurrentMap) return false;

    if (m_uCurrentMap->endpic[0])
        behavior = WI_SHOW_NEXT_DONE;
    else
        behavior = WI_SHOW_NEXT_LOC | WI_SHOW_NEXT_EPISODAL;

    return true;
}

bool MapInfoManager::legacyShowNextLocBehaviour(int& behavior) {
    int gamemap = m_game->m_map.m_mapNum;
    if (WadManager::get()->getGameMode() != commercial &&
        (gamemap == 8 || (WadManager::get()->getMission() == Mission::tc_chex && gamemap == 5)))
        behavior = WI_SHOW_NEXT_DONE;
    else
        behavior = WI_SHOW_NEXT_LOC;

    if (m_game->finaleShortcut()) behavior = WI_SHOW_NEXT_DONE;

    return true;
}

bool MapInfoManager::doomSkipDrawShowNextLoc(bool& skip) {
    if (!m_doomCurrentMap) return false;

    skip = !!m_doomEndData;

    return true;
}

bool MapInfoManager::uSkipDrawShowNextLoc(bool& skip) {
    if (!m_uCurrentMap) return false;
    skip = (m_uCurrentMap->endpic[0] && strcmp(m_uCurrentMap->endpic, "-") != 0);
    return true;
}

bool MapInfoManager::legacySkipDrawShowNextLoc(bool& skip) {
    skip = false;
    if (m_game->finaleShortcut()) skip = true;
    return true;
}

void MapInfoManager::prepareFinished() {
    if (doomPrepareFinished()) return;
    if (uPrepareFinished()) return;
    legacyPrepareFinished();
}

bool MapInfoManager::doomPrepareFinished() {
    if (!m_doomLastMap) return false;
    auto& in = m_game->m_intermissionScreen;

    in.lf_author = (m_doomLastMap->flags & DMI_SHOW_AUTHOR) ? m_doomLastMap->author : nullptr;

    if (m_doomLastMap->title_patch) {
        in.lf_levelname = nullptr;
        in.lf_levelpic = m_doomLastMap->title_patch;
    } else {
        in.lf_levelname = m_doomLastMap->nice_name;
        in.lf_levelpic = nullptr;
    }

    return true;
}

bool MapInfoManager::uPrepareFinished() {
    if (!m_uLastMap) return false;
    auto& in = m_game->m_intermissionScreen;

    if (m_uLastMap->levelname && m_uLastMap->levelpic[0] == 0) {
        in.lf_levelname = m_uLastMap->levelname;
        in.lf_levelpic = nullptr;
        in.lf_author = m_uLastMap->author;

        return true;
    } else if (m_uLastMap->levelpic[0]) {
        in.lf_levelname = nullptr;
        in.lf_levelpic = m_uLastMap->levelpic;
        in.lf_author = nullptr;

        return true;
    }

    return false;
}

bool MapInfoManager::legacyPrepareFinished() {
    auto& in = m_game->m_intermissionScreen;
    in.lf_levelname = nullptr;
    in.lf_levelpic = nullptr;
    in.lf_author = nullptr;

    return true;
}

void MapInfoManager::prepareEntering() {
    if (doomPrepareEntering()) return;
    if (uPrepareEntering()) return;
    legacyPrepareEntering();
}

bool MapInfoManager::doomPrepareEntering() {
    if (!m_doomNextMap) return false;
    auto& in = m_game->m_intermissionScreen;

    in.el_author = (m_doomNextMap->flags & DMI_SHOW_AUTHOR) ? m_doomNextMap->author : nullptr;

    if (m_doomNextMap->title_patch) {
        in.el_levelname = nullptr;
        in.el_levelpic = m_doomNextMap->title_patch;
    } else {
        in.el_levelname = m_doomNextMap->nice_name;
        in.el_levelpic = nullptr;
    }

    return true;
}

bool MapInfoManager::uPrepareEntering() {
    if (!m_uNextMap) return false;
    auto& in = m_game->m_intermissionScreen;

    if (m_uNextMap->levelname && m_uNextMap->levelpic[0] == 0) {
        in.el_levelname = m_uNextMap->levelname;
        in.el_levelpic = nullptr;
        in.el_author = m_uNextMap->author;

        return true;
    } else if (m_uNextMap->levelpic[0]) {
        in.el_levelname = nullptr;
        in.el_levelpic = m_uNextMap->levelpic;
        in.el_author = nullptr;

        return true;
    }

    return false;
}

bool MapInfoManager::legacyPrepareEntering() {
    auto& in = m_game->m_intermissionScreen;
    in.el_levelname = nullptr;
    in.el_levelpic = nullptr;
    in.el_author = nullptr;

    return true;
}

int MapInfoManager::prepareFinale() {
    int b;
    if (doomPrepareFinale(b)) return b;
    if (uPrepareFinale(b)) return b;
    legacyPrepareFinale(b);
    return b;
}

bool MapInfoManager::doomPrepareFinale(int& behavior) {
    if (!m_doomCurrentMap) return false;

    if (m_doomCurrentCluster != m_doomNextCluster)
        if ((m_doomNextCluster && m_doomNextCluster->enter_text) ||
            (m_doomCurrentCluster && m_doomCurrentCluster->exit_text)) {
            behavior = WD_START_FINALE;
            return true;
        }

    if (m_doomEndData)
        behavior = WD_VICTORY;
    else
        behavior = 0;

    return true;
}

bool MapInfoManager::uPrepareFinale(int& behavior) {
    if (!m_uCurrentMap) return false;

    if (m_uCurrentMap->intertextsecret && m_game->m_secretExit) {
        if (m_uCurrentMap->intertextsecret[0] != '-') // '-' means that any default intermission was cleared.
            behavior = WD_START_FINALE;
        else
            behavior = 0;

        return true;
    } else if (m_uCurrentMap->intertext && !m_game->m_secretExit) {
        if (m_uCurrentMap->intertext[0] != '-') // '-' means that any default intermission was cleared.
            behavior = WD_START_FINALE;
        else
            behavior = 0;

        return true;
    } else if (m_uCurrentMap->endpic[0] && m_uCurrentMap->endpic[0] != '-' && !m_game->m_secretExit) {
        behavior = WD_VICTORY;

        return true;
    }

    return false;
}

bool MapInfoManager::legacyPrepareFinale(int& behavior) {
    behavior = 0;
    GameMode gamemode = WadManager::get()->getGameMode();
    Mission gamemission = WadManager::get()->getMission();
    int gamemap = m_game->m_map.m_mapNum;
    int gameepisode = m_game->m_map.m_episode;

    if (gamemode == commercial && gamemission != Mission::pack_nerve) {
        switch (gamemap) {
        case 15:
        case 31:
            if (!m_game->m_secretExit) break;
            // fallthrough
        case 6:
        case 11:
        case 20:
        case 30:
            behavior = WD_START_FINALE;
            break;
        }
    } else if (gamemission == Mission::pack_nerve && m_game->allowIncompatibility() && gamemap == 8)
        behavior = WD_START_FINALE;
    else if (gamemap == 8)
        behavior = WD_VICTORY;
    else if (gamemap == 5 && gamemission == Mission::tc_chex)
        behavior = WD_VICTORY;

    if (m_game->finaleShortcut()) behavior = WD_START_FINALE;

    return true;
}

void MapInfoManager::startFinale() {
    if (doomStartFinale()) {
        m_finaleOwner = finale_owner_doom;
        return;
    }

    if (uStartFinale()) {
        m_finaleOwner = finale_owner_u;
        return;
    }

    m_finaleOwner = finale_owner_legacy;
}

bool MapInfoManager::doomStartFinale() {
    if (!m_doomCurrentMap) return false;

    const DoomMapInfoCluster* finale_cluster;
    auto& f = m_game->m_finaleScreen;

    if (m_doomNextCluster && m_doomNextCluster->enter_text) {
        finale_cluster = m_doomNextCluster;
        f.finaletext = finale_cluster->enter_text;
    } else if (m_doomCurrentCluster && m_doomCurrentCluster->exit_text) {
        finale_cluster = m_doomCurrentCluster;
        f.finaletext = finale_cluster->exit_text;
    } else {
        f.finaletext = nullptr;
        f.finalepatch = nullptr;
        f.finaleflat = nullptr;

        return true;
    }

    if (finale_cluster->flat)
        f.finaleflat = finale_cluster->flat;
    else
        f.finaleflat = "FLOOR4_8";

    if (finale_cluster->pic)
        f.finalepatch = finale_cluster->pic;
    else
        f.finalepatch = NULL;

    return true;
}

bool MapInfoManager::uStartFinale() {
    if (!m_uCurrentMap) return false;
    auto& f = m_game->m_finaleScreen;

    // '-' means that any default intermission was cleared.
    if (m_uCurrentMap->intertextsecret && m_game->m_secretExit && m_uCurrentMap->intertextsecret[0] != '-')
        f.finaletext = m_uCurrentMap->intertextsecret;
    else if (m_uCurrentMap->intertext && !m_game->m_secretExit && m_uCurrentMap->intertext[0] != '-')
        f.finaletext = m_uCurrentMap->intertext;

    // this is to avoid a crash on a missing text in the last map.
    if (!f.finaletext) f.finaletext = "The End";

    if (m_uCurrentMap->interbackdrop[0]) {
        if (WadManager::get()->lumpExists(m_uCurrentMap->interbackdrop)) f.finalepatch = m_uCurrentMap->interbackdrop;
    }

    if (!f.finaleflat) f.finaleflat = "FLOOR4_8"; // use a single fallback for all maps.

    return true;
}

bool MapInfoManager::finaleTicker() {
    auto& f = m_game->m_finaleScreen;

    if (m_finaleOwner == finale_owner_doom) {
        if (!f.doomTicker()) m_finaleOwner = finale_owner_legacy;
        return true;
    }

    if (m_finaleOwner == finale_owner_u) {
        if (!f.uTicker()) m_finaleOwner = finale_owner_legacy;
        return true;
    }

    return false;
}

bool MapInfoManager::finaleDrawer(GUIRenderer& renderer) {
    auto& f = m_game->m_finaleScreen;

    if (m_finaleOwner == finale_owner_doom) {
        f.doomDrawer(renderer);
        return true;
    }

    if (m_finaleOwner == finale_owner_u) {
        f.uDrawer(renderer);
        return true;
    }

    return false;
}

void MapInfoManager::mapName(std::string& out) {
    if (doomMapName(out)) return;
    if (uMapName(out)) return;
    legacyMapName(out);
}

bool MapInfoManager::doomMapName(std::string& out) {
    if (!m_doomCurrentMap) return false;
    out = std::format("{}: {}", m_doomCurrentMap->lump_name, m_doomCurrentMap->nice_name);
    return true;
}

bool MapInfoManager::uMapName(std::string& out) {
    if (!m_uCurrentMap || !m_uCurrentMap->levelname) return false;

    const char* s;

    if (m_uCurrentMap->label)
        s = m_uCurrentMap->label;
    else
        s = m_uCurrentMap->mapname;

    if (s == m_uCurrentMap->mapname || strcmp(s, "-") != 0)
        out = std::format("{}: {}", s, m_uCurrentMap->levelname);
    else
        out = std::format("{}", m_uCurrentMap->levelname);

    return true;
}

bool MapInfoManager::legacyMapName(std::string& out) {
    int gamemap = m_game->m_map.m_mapNum;
    int gameepisode = m_game->m_map.m_episode;
    auto gamemode = WadManager::get()->getGameMode();
    auto gamemission = WadManager::get()->getMission();

    if (m_game->m_gameState == GS_LEVEL && gamemap > 0 && gameepisode > 0) {
        if (m_game->isHeretic()) {
            if (gameepisode < 6 && gamemap < 10) out += LevelNames[(gameepisode - 1) * 9 + gamemap - 1];
        } else {
            switch (gamemode) {
            case shareware:
            case registered:
            case retail:
                // Chex.exe always uses the episode 1 level title
                // eg. E2M1 gives the title for E1M1
                if (gamemission == Mission::tc_chex && gamemap < 10)
                    out += *mapnames[gamemap - 1];
                else if (gameepisode < 6 && gamemap < 10)
                    out += *mapnames[(gameepisode - 1) * 9 + gamemap - 1];
                break;

            default: // Ty 08/27/98 - modified to check mission for TNT/Plutonia
                if (gamemission == Mission::pack_tnt && gamemap < 33)
                    out += *mapnamest[gamemap - 1];
                else if (gamemission == Mission::pack_plut && gamemap < 33)
                    out += *mapnamesp[gamemap - 1];
                else if (gamemap < 34)
                    out += *mapnames2[gamemap - 1];
                break;
            }
        }
    }

    if (out.empty()) {
        out += gamemode == doom::commercial ? std::format("MAP{:02d}", gamemap)
                                            : std::format("E{}M{}", gameepisode, gamemap);
    }

    return true;
}

void MapInfoManager::mapLumpName(std::string& out, int episode, int map) {
    if (doomMapLumpName(out, episode, map)) return;
    legacyMapLumpName(out, episode, map);
}

bool MapInfoManager::doomMapLumpName(std::string& out, int episode, int map) {
    if (!m_doomMapInfo.loaded) return false;
    const DoomMapInfoMap* entry = getDoomMapEntry(map);
    if (!entry) return false;
    out = entry->lump_name;
    return true;
}

bool MapInfoManager::legacyMapLumpName(std::string& out, int episode, int map) {
    out = utils::vanillaMapLumpName(episode, map, m_game->m_mapFormat->map99);
    return true;
}

void MapInfoManager::mapMusic(MusicEnum& musicIndex, std::string& musicLump, int episode, int map) {
    if (doomMapMusic(musicIndex, musicLump, episode, map)) return;
    if (uMapMusic(musicIndex, musicLump, episode, map)) return;
    legacyMapMusic(musicIndex, musicLump, episode, map);
}

bool MapInfoManager::doomMapMusic(MusicEnum& musicIndex, std::string& musicLump, int episode, int map) {
    int level_num;

    auto wm = WadManager::get();

    if (wm->getGameMode() == commercial)
        level_num = map;
    else
        level_num = map + episode * 10;

    const DoomMapInfoMap* entry = getDoomMapEntry(level_num);

    if (!entry || !entry->music) return false;

    musicLump = wm->lumpExists(entry->music) ? entry->music : "";
    if (musicLump.empty()) return false;

    return true;
}

bool MapInfoManager::uMapMusic(MusicEnum& musicIndex, std::string& musicLump, int episode, int map) {
    const MapEntry* entry = getUMapEntry(episode, map);
    auto wm = WadManager::get();

    if (!entry || !entry->music[0]) return false;

    musicLump = wm->lumpExists(entry->music) ? entry->music : "";
    if (musicLump.empty()) return false;

    return true;
}

static inline int wrap(int i, int w) {
    while (i < 0) i += w;
    return i % w;
}

bool MapInfoManager::legacyMapMusic(MusicEnum& musicIndex, std::string& musicLump, int episode, int map) {
    MusicEnum ret = mus_None;

    if (WadManager::get()->getGameMode() == commercial)
        ret = (MusicEnum)(mus_runnin + wrap(map - 1, DOOM_MUSINFO - mus_runnin));
    else {
        static const int spmus[] = {
            mus_e3m4, mus_e3m2, mus_e3m3, mus_e1m5, mus_e2m7, mus_e2m4, mus_e2m6, mus_e2m5, mus_e1m9};

        if (m_game->isHeretic())
            ret =
                (MusicEnum)(heretic_mus_e1m1 + wrap((episode - 1) * 9 + map - 1, HERETIC_NUMMUSIC - heretic_mus_e1m1));
        else if (episode < 4)
            ret = (MusicEnum)(mus_e1m1 + wrap((episode - 1) * 9 + map - 1, mus_runnin - mus_e1m1));
        else
            ret = (MusicEnum)(spmus[wrap(map - 1, 9)]);
    }

    musicIndex = ret;
    return true;
}

LumpTexture MapInfoManager::getSkyTexture() {
    LumpTexture out{};
    if (doomSkyTexture(out)) return out;
    if (uSkyTexture(out)) return out;
    legacySkyTexture(out);
    return out;
}

bool MapInfoManager::doomSkyTexture(LumpTexture& out) {
    if (!m_doomCurrentMap || !m_doomCurrentMap->sky1.lump) {
        return false;
    }

    out = WadManager::get()->getWallTexture(m_doomCurrentMap->sky1.lump);
    return true;
}

bool MapInfoManager::uSkyTexture(LumpTexture& out) {
    if (!m_uCurrentMap || !m_uCurrentMap->skytexture[0]) {
        return false;
    }

    out = WadManager::get()->getWallTexture(m_uCurrentMap->skytexture);
    return true;
}

bool MapInfoManager::legacySkyTexture(LumpTexture& out) {
    auto wm = WadManager::get();

    if (m_game->m_mapFormat->doublesky)
        // *sky = Sky1Texture;
        throw std::runtime_error("TODO");
    else if (m_game->isHeretic()) {
        static const char* sky_lump_names[5] = {"SKY1", "SKY2", "SKY3", "SKY1", "SKY3"};

        if (m_game->m_map.m_episode < 6)
            out = wm->getWallTexture(sky_lump_names[m_game->m_map.m_episode - 1]);
        else
            out = wm->getWallTexture("SKY1");
    } else if (wm->getGameMode() == commercial) {
        out = wm->getWallTexture("SKY3");
        if (m_game->m_map.m_mapNum < 12)
            out = wm->getWallTexture("SKY1");
        else if (m_game->m_map.m_mapNum < 21)
            out = wm->getWallTexture("SKY2");
    } else {
        switch (m_game->m_map.m_episode) {
        case 1:
            out = wm->getWallTexture("SKY1");
            break;
        case 2:
            out = wm->getWallTexture("SKY2");
            break;
        case 3:
            out = wm->getWallTexture("SKY3");
            break;
        case 4: // Special Edition sky
            out = wm->getWallTexture("SKY4");
            break;
        default:
            out = wm->getWallTexture("SKY1");
            break;
        }
    }

    return true;
}

}