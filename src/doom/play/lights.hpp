#pragma once

#include "doom/map_types.hpp"
#include "doom/save.hpp"
#include "thinker.hpp"

namespace doom {

class FireFlicker : public Thinker {
public:
    FireFlicker(Game* game) : Thinker(game) {}

    void think() override;

    T_BEGIN(FireFlicker);
    Sector* sector = nullptr;
    int count = 0;
    int maxlight = 0;
    int minlight = 0;
    T_END(FireFlicker);
};

class LightFlash : public Thinker {
public:
    LightFlash(Game* game) : Thinker(game) {}

    void think() override;
    
    T_BEGIN(LightFlash);
    Sector* sector = nullptr;
    int count = 0;
    int maxlight = 0;
    int minlight = 0;
    int maxtime = 0;
    int mintime = 0;
    T_END(LightFlash);
};

class Strobe : public Thinker {
public:
    Strobe(Game* game) : Thinker(game) {}

    void think() override;

    T_BEGIN(Strobe);
    Sector* sector = nullptr;
    int count = 0;
    int minlight = 0;
    int maxlight = 0;
    int darktime = 0;
    int brighttime = 0;
    T_END(Strobe);
};

class Glow : public Thinker {
public:
    Glow(Game* game) : Thinker(game) {}

    void think() override;

    T_BEGIN(Glow);
    Sector* sector = nullptr;
    int minlight = 0;
    int maxlight = 0;
    int direction = 0;
    T_END(Glow);
};

}