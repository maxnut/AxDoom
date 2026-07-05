#pragma once

#include "doom/fixed.hpp"
#include "doom/save.hpp"
#include "thinker.hpp"

namespace doom {

constexpr int SCROLL_TOP = 0x01;
constexpr int SCROLL_MID = 0x02;
constexpr int SCROLL_BOTTOM = 0x04;

constexpr int SCROLL_TEXTURE = 0x01;
constexpr int SCROLL_STATIC = 0x02;
constexpr int SCROLL_PLAYER = 0x04;
constexpr int SCROLL_MONSTER = 0x08;

constexpr int THRUST_STATIC = 0x01;
constexpr int THRUST_PLAYER = 0x02;
constexpr int THRUST_MONSTER = 0x04;
constexpr int THRUST_PROJECTILE = 0x08;
constexpr int THRUST_WINDTHRUST = 0x10;

constexpr int THRUST_GROUNDED = 0x20;
constexpr int THRUST_AIRBORNE = 0x40;
constexpr int THRUST_CEILING = 0x80;

constexpr int THRUST_LOCATION_SHIFT = 5;

class Scroll : public Thinker {
public:
    enum Kind {
        Control,
        Side,
    };

    virtual void think() override;

    void updateSideScrollerPosition(Fixed dx, Fixed dy);

    Scroll(Game* game, Kind kind)
        : Thinker(game)
        , m_kind(kind) {}

public:
    T_BEGIN(Scroll);
    Fixed dx = 0;
    Fixed dy = 0;
    int affectee = 0;
    int flags = 0;
    Kind m_kind;
    T_END(Scroll);
};

}