#pragma once

#include "doom/map_types.hpp"
#include "thinker.hpp"

namespace doom {

class FireFlicker : public Thinker {
public:
    FireFlicker(Game* game) : Thinker(game) {}

    void think() override;

    Sector* sector = nullptr;
    int count = 0;
    int maxlight = 0;
    int minlight = 0;

};

class LightFlash : public Thinker {
public:
    LightFlash(Game* game) : Thinker(game) {}

    void think() override;
    
    Sector* sector = nullptr;
    int count = 0;
    int maxlight = 0;
    int minlight = 0;
    int maxtime = 0;
    int mintime = 0;

};

class Strobe : public Thinker {
public:
    Strobe(Game* game) : Thinker(game) {}

    void think() override;

    Sector* sector = nullptr;
    int count = 0;
    int minlight = 0;
    int maxlight = 0;
    int darktime = 0;
    int brighttime = 0;

};

class Glow : public Thinker {
public:
    Glow(Game* game) : Thinker(game) {}

    void think() override;

    Sector* sector = nullptr;
    int minlight = 0;
    int maxlight = 0;
    int direction = 0;

};

}