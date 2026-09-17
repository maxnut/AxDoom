#pragma once

#include "doom/angle.hpp"
#include "doom/fixed.hpp"

namespace doom {

extern std::array<Fixed, 4096> g_doomFineTangent;
extern std::array<Fixed, 10240> g_doomFineSine;
extern std::array<Angle, 2049> g_doomTanToAngle;

}