#include "elevator.hpp"
#include "doom/specials.hpp"
#include "doom/game.hpp"

namespace doom {

void Elevator::think() {
    auto& p = m_game->m_playManager;
    PlaneMoveResult res;

    if (direction < 0) // moving down
    {
        res = p.moveCeilingPlane //jff 4/7/98 reverse order of ceiling/floor
            (sector, speed, ceilingdestheight, NO_CRUSH, direction, false);
        if (res == ok || res == pastdest) // jff 4/7/98 don't move ceil if blocked
            p.moveFloorPlane(
                sector, speed, floordestheight, NO_CRUSH, direction, false);
    } else // up
    {
        res = p.moveFloorPlane //jff 4/7/98 reverse order of ceiling/floor
            (sector, speed, floordestheight, NO_CRUSH, direction, false);
        if (res == ok || res == pastdest) // jff 4/7/98 don't move floor if blocked
            p.moveCeilingPlane(
                sector, speed, ceilingdestheight, NO_CRUSH, direction, false);
    }

    // make floor move sound
    // if (!(p.m_levelTime & 7))
    //     S_LoopSectorSound(sector, sfx_stnmov, 8); TODO sound

    if (res == pastdest) // if destination height acheived
    {
        sector->m_floordata = nullptr; //jff 2/22/98
        sector->m_ceilingdata = nullptr; //jff 2/22/98
        p.removeThinker(shared_from_this()); // remove elevator from actives

        // make floor stop sound
        m_game->startSectorSound(sector, sfx_pstop);
    }
}

}