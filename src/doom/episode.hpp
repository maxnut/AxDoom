#pragma once

#include <string>

namespace wad {
class Map;
}

namespace doom {

struct Episode {
    std::string map_lump;
    std::string name;
    std::string pic_name;
    char key = 0;
    bool vanilla = false;
    wad::Map* m_map = nullptr;
};

}