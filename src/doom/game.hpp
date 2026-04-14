#pragma once

#include "doom/info.hpp"
#include "wad/wad.hpp"

#include <span>
#include <vector>

class Game {
public:
    void loadMap(const wad::Map& map);
    
protected:
    std::vector<MobjInfo> m_mobjInfo;    
    int m_mobjTypeZero;
    std::span<State> m_states;
    std::span<const char*> m_spritenames;
};

class DoomGame : public Game {
    DoomGame();
};