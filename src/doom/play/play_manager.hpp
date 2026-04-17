#pragma once

#include "doom/manager.hpp"
#include "doom/mobj.hpp"
#include "thinker.hpp"

#include <array>
#include <memory>
#include <vector>

namespace doom {

class PlayManager : Manager {
public:
    PlayManager(Game& game) : Manager(game) {}

    // P_Ticker
    void tick() override;
    
    std::shared_ptr<Mobj> spawnMobj(Fixed x, Fixed y, Fixed z, MobjType type);
    std::shared_ptr<Mobj> spawnMapThing(const Thing& thing);

    void addThinker(std::shared_ptr<Thinker> thinker);
    void updateThinkerClass(std::shared_ptr<Thinker> thinker);

private:
    // P_RunThinkers
    void runThinkers();
    // P_CleanThinkers
    void cleanThinkers();

    MobjType findDoomedNum(short type);
    bool isTypeMatch(unsigned doomednum, int type);
    bool shouldSpawnMapThing(int options);
    bool shouldSpawnPlayer(const Thing& thing);
    void trySpawnPlayer(const Thing& thing, int player);

private:
    std::array<std::vector<std::shared_ptr<Thinker>>, th_all + 1> m_thinkers;
    std::vector<Thing> m_deathmatchStarts;
    size_t m_levelTime = 0;
};

}