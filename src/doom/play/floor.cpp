#include "floor.hpp"
#include "doom/game.hpp"

namespace doom {

void Floor::think() {
    m_game->m_mapFormat->moveFloor(this);
}

}