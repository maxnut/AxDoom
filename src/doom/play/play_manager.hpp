#pragma once

#include "cast.hpp"
#include "doom/manager.hpp"
#include "doom/mobj.hpp"
#include "thinker.hpp"

#include <array>
#include <memory>
#include <vector>

namespace doom {

class PlayManager : Manager {
public:
    PlayManager(Game* game) : Manager(game) {}

    // P_Ticker
    void tick() override;
    
    template<typename MobjT = Mobj>
    std::shared_ptr<MobjT> spawnMobj(Fixed x, Fixed y, Fixed z, MobjType type) {
        auto mobj = std::make_shared<MobjT>(m_game);
        spawnMobj(cast<Mobj>(mobj), x, y, z, type);
        return mobj;
    }
    void removeMobj(std::shared_ptr<Mobj> mobj);

    std::shared_ptr<Mobj> spawnMapThing(const Thing& thing);

    void spawnBlood(Fixed x, Fixed y, Fixed z, int damage, Mobj* bleeder);
    void bloodSplatter(Fixed x, Fixed y, Fixed z, Mobj* originator);
    void addThinker(std::shared_ptr<Thinker> thinker);
    void updateThinkerClass(std::shared_ptr<Thinker> thinker);
    void removeThinker(std::shared_ptr<Thinker> thinker);
    void appendSpecHit(Linedef* linedef) { m_specHits.push_back(linedef); }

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
    void spawnPlayer(const Thing& thing, int player);

    void spawnMobj(std::shared_ptr<Mobj> mobj, Fixed x, Fixed y, Fixed z, MobjType type);
    
public:
    std::array<std::vector<std::shared_ptr<Thinker>>, th_all + 1> m_thinkers;
    std::vector<Thing> m_deathmatchStarts;
    std::vector<Linedef*> m_specHits;
    size_t m_levelTime = 0;
};

}