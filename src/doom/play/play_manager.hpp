#pragma once

#include "doom/manager.hpp"
#include "doom/mobj.hpp"
#include "thinker.hpp"

#include <memory>
#include <vector>

class PlayManager : Manager {
public:
    PlayManager(Game& game) : Manager(game) {}

    // P_Ticker
    void tick() override;
    
    std::shared_ptr<Mobj> spawnMobj(Fixed x, Fixed y, Fixed z, MobjType type);

private:
    // P_RunThinkers
    void runThinkers();
    // P_CleanThinkers
    void cleanThinkers();

private:
    std::vector<std::shared_ptr<Thinker>> m_thinkers;
    size_t m_levelTime = 0;
};