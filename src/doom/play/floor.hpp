#pragma once

#include "doom/map_types.hpp"
#include "doom/play/thinker.hpp"
#include "doom/save.hpp"
#include "doom/specials.hpp"

namespace doom {

class Floor : public Thinker {
public:
    Floor(Game* game)
        : Thinker(game) {}

    void think() override;

public:
    T_BEGIN(Floor);

    FloorMoveType type = lowerFloor;
    int crush = 0;
    Sector* sector = nullptr;
    int direction = 0;
    NewSpecial newspecial{};
    Fixed floordestheight = 0;
    Fixed speed = 0;

    // hexen
    int delayCount = 0;
    int delayTotal = 0;
    Fixed stairsDelayHeight = 0;
    Fixed stairsDelayHeightDelta = 0;
    Fixed resetHeight = 0;
    short resetDelay = 0;
    short resetDelayCount = 0;
    byte textureChange = 0;

    // zdoom
    bool hexencrush = false;

    T_END(Floor);

    LumpTexture texture{};
};

}