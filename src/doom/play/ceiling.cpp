#include "ceiling.hpp"
#include "doom/game.hpp"

namespace doom {

void Ceiling::think() {
    if(direction == 0) return;
    m_game->m_mapFormat->moveCeiling(this);
}

}