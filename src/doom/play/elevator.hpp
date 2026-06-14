#pragma once

#include "doom/play/thinker.hpp"
#include "doom/specials.hpp"

namespace doom {

class Elevator : public Thinker {
public:
    Elevator(Game* game) : Thinker(game) {}

    void think() override;

public:
    ElevatorType type = elevateUp;
    Sector* sector = nullptr;
    int direction = 0;
    Fixed floordestheight = 0;
    Fixed ceilingdestheight = 0;
    Fixed speed = 0;
};

}