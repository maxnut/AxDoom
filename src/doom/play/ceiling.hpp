#pragma once

#include "doom/map_types.hpp"
#include "doom/play/thinker.hpp"
#include "doom/specials.hpp"

namespace doom {

class Ceiling : public Thinker {
public:
    Ceiling(Game* game) : Thinker(game) {}

    void think() override;

public:
    CeilingType type;
    Sector* sector;
    Fixed bottomheight;
    Fixed topheight;
    Fixed speed;
    Fixed oldspeed;
    int crush;

    //jff 02/04/98 add these to support ceiling changers
    NewSpecial newspecial;
    LumpTexture texture;

    // 1 = up, 0 = waiting, -1 = down
    int direction;

    // ID
    int tag;
    int olddirection;
    struct ceilinglist* list; // jff 2/22/98 copied from killough's plats

    // zdoom
    Fixed speed2;
    CrushMode crushmode;
    byte silent;
};

}