#pragma once

#include "doom/fixed.hpp"
#include "doom/angle.hpp"

namespace doom {

struct Camera {
    Fixed x = 0;
    Fixed y = 0;
    Fixed z = 0;
    Fixed PrevX = 0;
    Fixed PrevY = 0;
    Fixed PrevZ = 0;
    Angle angle = 0;
    Angle pitch = 0;
    Angle PrevAngle = 0;
    Angle PrevPitch = 0;
    int type = 0;
};

}