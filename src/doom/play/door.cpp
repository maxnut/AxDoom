#include "door.hpp"
#include "doom/game.hpp"

namespace doom {

void Door::think() {
    m_game->m_mapFormat->verticalDoor(this);
}

}