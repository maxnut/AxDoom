#include "doom/game.hpp"
#include "doom/map.hpp"
#include "doom/map_types.hpp"
#include "doom/mobj.hpp"

namespace doom {

template <typename F>
bool Map::blockLinesIterator(int x, int y, F&& func) {
    if (x < 0 || y < 0 || x >= m_blockmap.m_columns || y >= m_blockmap.m_rows) {
        return true;
    }

    size_t idx = y * m_blockmap.m_columns + x;

    if (m_game->m_mapFormat->polyobjs) {}

    auto& list = m_blockmap.m_blocklist.at(idx);
    size_t i = 0;
    if ((!m_game->hasDemoCompatibility() && !m_game->isMBF21()) || (m_game->isMBF21() && m_game->m_skipBlStart)) {
        i++;
    }
    for (; i < list.size(); i++) {
        assert(list[i] >= 0 && list[i] < m_linedefs.size());
        Linedef& line = m_linedefs[list[i]];
        if (line.validcount == m_validCount) continue;
        line.validcount = m_validCount;
        if (!func(line)) return false;
    }
    return true;
}

template <typename F>
bool Map::blockThingsIterator(int x, int y, F&& func) {
    Mobj* mobj;
    if (!(x < 0 || y < 0 || x >= m_blockmap.m_columns || y >= m_blockmap.m_rows))
        for (mobj = m_blockmap.m_blocklinks[y * m_blockmap.m_columns + x]; mobj; mobj = mobj->bnext)
            if (!func(mobj)) return false;
    return true;
}

}
