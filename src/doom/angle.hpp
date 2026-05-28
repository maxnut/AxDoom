#pragma once

#include "doom/fixed.hpp"

namespace doom {

constexpr unsigned FINEANGLES =              8192;
constexpr unsigned FINEMASK =                (FINEANGLES-1);

// 0x100000000 to 0x2000
constexpr unsigned ANGLETOFINESHIFT =        19;

// Binary Angle Measument, BAM.
constexpr unsigned ANG45 =   0x20000000;
constexpr unsigned ANG90 =   0x40000000;
constexpr unsigned ANG135 =  0x60000000;
constexpr unsigned ANG180 =  0x80000000;
constexpr unsigned ANG225 =  0xa0000000;
constexpr unsigned ANG270 =  0xc0000000;
constexpr unsigned ANG315 =  0xe0000000;
constexpr unsigned ANG1 =      (ANG45/45);
constexpr unsigned ANG60 =     (ANG180 / 3);
constexpr unsigned ANGLE_MAX = 0xffffffff;
#ifndef M_PI
constexpr double M_PI =    3.14159265358979323846;
#endif

constexpr unsigned FIXED_PI = 205887;

constexpr unsigned SLOPERANGE = 2048;
constexpr unsigned SLOPEBITS =    11;
constexpr unsigned DBITS =      (FRACBITS-SLOPEBITS);

class Game;

class Angle {
public:
    Angle() = default;
    Angle(unsigned value) : m_value(value) {}

    operator unsigned() const { return m_value; }

    Fixed toFixed() const;
    Fixed toSlope(const Game& game) const;
    float toDegrees() const { return (90.f - (float)(m_value>>ANGLETOFINESHIFT) * 360.f / FINEANGLES)/* * (float)M_PI / 180.f*/; }

public:
    unsigned m_value;
};

}