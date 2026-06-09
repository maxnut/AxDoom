#include "plat.hpp"
#include "doom/game.hpp"

namespace doom {

void Plat::think() {
    if(status == in_stasis) return;
    m_game->m_mapFormat->platRaise(this);
}

}