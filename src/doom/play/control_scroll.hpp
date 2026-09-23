#pragma once

#include "scroll.hpp"
namespace doom {

class ControlScroll : public Scroll {
public:
    enum Kind { Floor, Carry, Side, Ceiling };

    ControlScroll(Game* game, Kind kind)
        : Scroll(game, Scroll::Kind::Control), m_kind(kind) {}

    void think() override {
        switch(m_kind) {
            case Floor: return floor();
            case Ceiling: return ceiling();
            case Carry: return carry();
            case Side: return side();
        }
    }

    void update();

    void floor();
    void ceiling();
    void carry();
    void side();

public:
    T_BEGIN(ControlScroll);
    int control = 0;
    Fixed last_height = 0;
    Fixed vdx = 0;
    Fixed vdy = 0;
    int accel = 0;
    Kind m_kind{};
    T_END(ControlScroll);
};

}