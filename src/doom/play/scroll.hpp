#pragma once

#include "doom/fixed.hpp"
#include "thinker.hpp"

namespace doom {

class Scroll : public Thinker {
public:
    Scroll(Game* game)
        : Thinker(game) {}

public:
    Fixed dx = 0;
    Fixed dy = 0;
    int affectee = 0;
    int flags = 0;
};

}