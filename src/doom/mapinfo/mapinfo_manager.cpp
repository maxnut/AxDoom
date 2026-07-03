#include "mapinfo_manager.hpp"
#include "doom/fixed.hpp"
#include "doom/game.hpp"
#include "doom/mapinfo/doom/parser.hpp"
#include "doom/skill_info.hpp"
#include "spdlog/spdlog.h"
#include "wad_manager.hpp"
#include <format>
#include <fstream>
#include <iostream>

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
        if (id == map.level_num)
            return &map;
    }
    return nullptr;
}

DoomMapInfoCluster* MapInfoManager::getDoomClusterEntry(int id) {
    for (auto& c : m_doomMapInfo.m_clusters) {
        if (id == c.id)
            return &c;
    }
    return nullptr;
}

MapEntry* MapInfoManager::getUMapEntry(int episode, int map) {
    char lumpname[9];

    std::string mapName = WadManager::get()->getGameMode() == doom::commercial ? std::format("MAP{:02d}", map)
                                                                               : std::format("E{}M{}", episode, map);

    snprintf(lumpname, sizeof(lumpname), "%s", mapName.c_str());

    for (auto& map : m_uMaps)
        if (!strcasecmp(lumpname, map.mapname))
            return &map;

    return nullptr;
}

MapInfoFlags MapInfoManager::getMapFlags() {
    MapInfoFlags flags;

    if (doomMapFlags(flags))
        return flags;

    // if (dsda_HexenMapFlags(&flags))
    //     return flags;

    if (uMapFlags(flags))
        return flags;

    legacyMapFlags(flags);

    return flags;
}

bool MapInfoManager::doomMapFlags(MapInfoFlags& flags) {
    if (!m_doomCurrentMap)
        return false;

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

    if (!x)
        return 0;

    result = 0;

    sscanf(x, "%d.%8s", (int*)&result, frac);
    negative = (x && x[0] == '-');
    result = abs(result);
    result.m_value <<= FRACBITS;

    if (frac[0])
        result += (Fixed)((int64_t)atoi(frac) * FRACUNIT / pow10[strlen(frac) - 1]);

    return negative ? Fixed(-result) : result;
}

Fixed MapInfoManager::getGravity() {
    Fixed gravity;

    if (doomGravity(gravity))
        return gravity;

    // if (dsda_HexenGravity(&Gravity))
    //     return Gravity;

    if (uGravity(gravity))
        return gravity;

    legacyGravity(gravity);

    return gravity;
}

bool MapInfoManager::doomGravity(Fixed& gravity) {
    if (!m_doomCurrentMap || !m_doomCurrentMap->gravity)
        return false;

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

    if (doomAirControl(airControl))
        return airControl;

    // if (dsda_HexenAirControl(&airControl))
    //     return airControl;

    if (uAirControl(airControl))
        return airControl;

    legacyAirControl(airControl);

    return airControl;
}

bool MapInfoManager::doomAirControl(Fixed& airControl) {
    if (!m_doomCurrentMap || !m_doomCurrentMap->air_control)
        return false;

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
    if (!WadManager::get()->getWadPreferences().m_mapInfo)
        return;
    auto data = WadManager::get()->getLumpData("MAPINFO");
    if (data.empty())
        return;
    MapInfoParser parser(m_game);
    m_doomMapInfo = parser.parseDoomMapInfo((unsigned char*)data.data(), data.size(), err);
}

void MapInfoManager::loadUMapInfo() {
    if (!WadManager::get()->getWadPreferences().m_mapInfo)
        return;
    auto data = WadManager::get()->getLumpData("UMAPINFO");
    if (data.empty())
        return;
    UMapInfoParser parser(m_game);
    m_uMaps = parser.parseUMapInfo((unsigned char*)data.data(), data.size(), err);
}

static void copyFactor(Fixed& dest, const char* source) {
    // We will compute integers with these,
    // and common human values (i.e., not powers of 2) are rounded down.
    // Add 1 (= 1/2^16) to yield expected results.
    // Otherwise, 0.2 * 15 would be 2 instead of 3.

    if (source)
        dest = stringToFixed(source) + 1;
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

    if (info.must_confirm)
        info2.must_confirm = strdup(info.must_confirm);

    if (info.name)
        info2.name = strdup(info.name);

    if (info.pic_name)
        info2.pic_name = strdup(info.pic_name);

    // if (info.text_color)
    //     info2.text_color = dsda_ColorNameToIndex(info.text_color);

    info2.flags = info.flags;
}

}