#include "mobj.hpp"
#include "doom/game.hpp"

namespace doom {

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
    return (health > 0) && ((flags & (MF_COUNTKILL | MF_CORPSE | MF_RESSURECTED)) == MF_COUNTKILL);
}

bool Mobj::isSentient() const {
    return health > 0 && info->m_seestate;
}

void Mobj::linkFromPosition() {
    Subsector* ss = subsector = m_game.pointInSubsector(x, y);
    if(!(flags & MF_NOSECTOR)) {
        ss->sector->m_mobjs.push_back(this);

        m_game.m_map.createSecnodeList(m_game, this, x, y);
    }

    if(!(flags & MF_NOBLOCKMAP)) {
        auto& bmap = m_game.m_map.m_blockmap;
        int blockx = Map::getSafeBlockX(x - bmap.m_xOrigin);
        int blocky = Map::getSafeBlockY(y - bmap.m_yOrigin);
        if (blockx>=0 && blockx < bmap.m_columns && blocky>=0 && blocky < bmap.m_rows) {
            bmap.m_mobjs[blocky*bmap.m_columns*blockx].push_back(this);
        }
    }
}

}