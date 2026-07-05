#pragma once

#include "doom/play/thinker.hpp"
#include "doom/save.hpp"
#include "doom/specials.hpp"

namespace doom {

class Door : public doom::Thinker {
public:
    Door(Game* game) : Thinker(game) {}

    void think() override;

public:
    T_BEGIN(Door);

    DoorType type = DoorType::normal;
    Sector* sector = nullptr;
    Fixed topheight = 0;
    Fixed speed = 0;

    // 1 = up, 0 = waiting at top, -1 = down
    int direction = 0;

    // tics to wait at the top
    int topwait = 0;
    // (keep in case a door going down is reset)
    // when it reaches 0, start going down
    int topcountdown = 0;

    //jff 1/31/98 keep track of line door is triggered by
    Linedef* line = nullptr;

    /* killough 10/98: sector tag for gradual lighting effects */
    int lighttag = 0;

    T_END(Door);
};

}