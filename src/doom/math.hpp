#pragma once

#include "doom/fixed.hpp"

namespace doom {

int slopeDiv(unsigned int num, unsigned int den);
int slopeDivEx(unsigned int num, unsigned int den);
Fixed approxDistance(Fixed dx, Fixed dy);

}