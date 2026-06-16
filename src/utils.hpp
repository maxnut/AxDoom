#pragma once

#include "BS_thread_pool.hpp"
#include "doom/map_types.hpp"
#include "wad_manager.hpp"

namespace utils {

LumpTexture tryGetSkyLine(const doom::Map& map, const doom::Sector* sec, const std::string& fallback);
LumpTexture tryGetFloorSkyLine(const doom::Map& map, const doom::Sector* sec, const std::string& fallback);
LumpTexture tryGetCeilingSkyLine(const doom::Map& map, const doom::Sector* sec, const std::string& fallback);
bool isSky(const std::string& name);

inline BS::light_thread_pool& getThreadPool() {
    static BS::light_thread_pool pool;
    return pool;
}

}