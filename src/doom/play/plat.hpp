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

    Sector* sector = nullptr;
    Fixed speed = 0;
    Fixed low = 0;
    Fixed high = 0;
    int wait = 0;
    int count = 0;
    PlatStatus status{};
    PlatStatus oldstatus{};
    int crush = 0;
    int tag = 0;
    PlatType type{};

    T_END(Plat);
};

}