#pragma once

#include "scroll.hpp"
namespace doom {

class ControlScroll : public Scroll {
public:
    enum Kind { Effect, Carry };

    ControlScroll(Game* game, Kind kind)
        : Scroll(game), m_kind(kind) {}

    void think() override {
        if (m_kind == Effect)
            effect();
        else
            carry();
    }

    void update();

    void effect();
    void carry();

    Kind getKind() const { return m_kind; }

public:
    int control = 0;
    Fixed last_height = 0;
    Fixed vdx = 0;
    Fixed vdy = 0;
    int accel = 0;

private:
    Kind m_kind;
};

}