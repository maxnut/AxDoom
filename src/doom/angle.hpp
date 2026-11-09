#pragma once

#include "doom/fixed.hpp"

namespace doom {

#define FINEANGLES              (8192)
#define FINEMASK                (FINEANGLES-1)

// 0x100000000 to 0x2000
#define ANGLETOFINESHIFT        (19)

// Binary Angle Measument, BAM.
#define ANG45   (0x20000000)
#define ANG90   (0x40000000)
#define ANG135  (0x60000000)
#define ANG180  (0x80000000)
#define ANG225  (0xa0000000)
#define ANG270  (0xc0000000)
#define ANG315  (0xe0000000)
#define ANG1      (ANG45/45)
#define ANG60     (ANG180 / 3)
#define ANGLE_MAX (0xffffffff)
#ifndef M_PI
#define M_PI     (3.14159265358979323846)
#endif

#define FIXED_PI  (205887)

#define SLOPERANGE  (2048)
#define SLOPEBITS     (11)
#define DBITS       (FRACBITS-SLOPEBITS)

class Game;

class Angle {
public:
    Angle() = default;
    Angle(unsigned value) : m_value(value) {}

    operator unsigned() const { return m_value; }

    Fixed toFixed() const;

public:
    unsigned m_value;
};

}