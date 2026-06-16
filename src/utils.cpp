#include "utils.hpp"
#include "BS_thread_pool.hpp"
#include "ankerl/unordered_dense.h"
#include "doom/map.hpp"
#include "doom/specials.hpp"

static ankerl::unordered_dense::map<std::string, std::string> s_skyFlatToTexture{
    {"F_SKY1", "SKY1"},
    {"F_SKY2", "SKY2"},
    {"F_SKY3", "SKY3"},
};

LumpTexture utils::tryGetSkyLine(const doom::Map& map, const doom::Sector* sec, const std::string& fallback) {
    const doom::Linedef* skyline = nullptr;
    if (sec->floorsky & doom::PL_SKYFLAT_LINE) {
        skyline = &map.m_linedefs[sec->floorsky & ~doom::PL_SKYFLAT_LINE];
    } else if (sec->ceilingsky & doom::PL_SKYFLAT_LINE) {
        skyline = &map.m_linedefs[sec->ceilingsky & ~doom::PL_SKYFLAT_LINE];
    }
    return skyline ? map.m_sidedefs[skyline->sidenum[0]].toptexture
                   : WadManager::get()->getTexture(s_skyFlatToTexture[fallback]);
}

LumpTexture utils::tryGetFloorSkyLine(const doom::Map& map, const doom::Sector* sec, const std::string& fallback) {
    const doom::Linedef* skyline = nullptr;
    if (sec->floorsky & doom::PL_SKYFLAT_LINE) {
        skyline = &map.m_linedefs[sec->floorsky & ~doom::PL_SKYFLAT_LINE];
    }
    return skyline ? map.m_sidedefs[skyline->sidenum[0]].toptexture
                   : WadManager::get()->getTexture(s_skyFlatToTexture[fallback]);
}

LumpTexture utils::tryGetCeilingSkyLine(const doom::Map& map, const doom::Sector* sec, const std::string& fallback) {
    const doom::Linedef* skyline = nullptr;
    if (sec->ceilingsky & doom::PL_SKYFLAT_LINE) {
        skyline = &map.m_linedefs[sec->ceilingsky & ~doom::PL_SKYFLAT_LINE];
    }
    return skyline ? map.m_sidedefs[skyline->sidenum[0]].toptexture
                   : WadManager::get()->getTexture(s_skyFlatToTexture[fallback]);
}

bool utils::isSky(const std::string& name) {
    return s_skyFlatToTexture.contains(name);
}