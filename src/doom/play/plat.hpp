#pragma once

#include "doom/map_types.hpp"
#include "doom/play/thinker.hpp"
#include "doom/save.hpp"
#include "doom/specials.hpp"

namespace doom {

class Plat : public Thinker {
public:
    Plat(Game* game) : Thinker(game) {}

    void think() override;

public:
    T_BEGIN(Plat);

    Sector* sector;
    Fixed speed;
    Fixed low;
    Fixed high;
    int wait;
    int count;
    PlatStatus status;
    PlatStatus oldstatus;
    int crush;
    int tag;
    PlatType type;

    T_END(Plat);
};

}