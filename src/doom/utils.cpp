#include "utils.hpp"

#include <cmath>

namespace doom {

byte utils::floatToPercent(float x) {
    float flr;

    if (x > 1.f)
        x = 1.f;

    if (x < 0.f)
        x = 0.f;

    flr = std::floor(x * 100);

    return (byte) flr;
}

}