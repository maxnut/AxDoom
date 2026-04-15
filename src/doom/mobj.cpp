#include "mobj.hpp"
#include "doom/game.hpp"

int Mobj::getSpawnHealth() const {
    if (type == MT_SKULL || flags & MF_COUNTKILL) {
        int result;
        if (flags & MF_FRIEND) {
            if (m_game.m_skillInfo.friend_health_factor) {
                result = Fixed::mul(info->m_spawnhealth, m_game.m_skillInfo.friend_health_factor);

                return result > 0 ? result : 1;
            }
        }
        else if (m_game.m_skillInfo.monster_health_factor) {
            result = Fixed::mul(info->m_spawnhealth, m_game.m_skillInfo.monster_health_factor);

            return result > 0 ? result : 1;
        }
    }

    return info->m_spawnhealth;
}

bool Mobj::isAlive() const {
    #define ALIVE(thing) ((thing->health > 0) && ((thing->flags & (MF_COUNTKILL | MF_CORPSE | MF_RESSURECTED)) == MF_COUNTKILL))
}