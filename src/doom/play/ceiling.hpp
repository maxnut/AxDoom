#pragma once

#include "doom/map_types.hpp"
#include "doom/play/thinker.hpp"
#include "doom/save.hpp"
#include "doom/specials.hpp"

namespace doom {

class Ceiling : public Thinker {
public:
    Ceiling(Game* game) : Thinker(game) {}

    void think() override;

public:
    T_BEGIN(Ceiling);

    CeilingType type{};
    Sector* sector = nullptr;
    Fixed bottomheight = 0;
    Fixed topheight = 0;
    Fixed speed = 0;
    Fixed oldspeed = 0;
    int crush = 0;

    //jff 02/04/98 add these to support ceiling changers
    NewSpecial newspecial{};

    // 1 = up, 0 = waiting, -1 = down
    int direction = 0;

    // ID
    int tag = 0;
    int olddirection = 0;

    // zdoom
    Fixed speed2 = 0;
    CrushMode crushmode{};
    byte silent = 0;

    T_END(Ceiling);

    LumpTexture texture{};
};

}