#pragma once

#include "doom/info.hpp"
#include "doom/map.hpp"
#include "doom/skill_info.hpp"
#include "wad/wad.hpp"

#include <span>
#include <vector>

class Game {
public:
    void loadMap(const wad::Map& map);
    
public:
    std::vector<MobjInfo> m_mobjInfo;    
    int m_mobjTypeZero;
    std::span<State> m_states;
    std::span<const char*> m_spritenames;

    Map m_map;
    SkillInfo m_skillInfo;
};

class DoomGame : public Game {
    DoomGame();
};