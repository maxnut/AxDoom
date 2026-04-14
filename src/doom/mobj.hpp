#pragma once

#include "doom/fixed.hpp"
#include "doom/info.hpp"
#include "doom/play/thinker.hpp"

class Mobj : public Thinker {
public:
    void think() override {}

public:
    Fixed m_x, m_y, m_z;
    Angle m_angle;
    Spritenum m_spritenum;
    int m_frame;
};