#pragma once

#include "doom/fixed.hpp"

namespace doom {

constexpr int USERANGE =        (64*FRACUNIT);
constexpr int MELEERANGE =      (64*FRACUNIT);
constexpr int MISSILERANGE =    (32*64*FRACUNIT);

// a couple of explicit constants for non-melee things that used to use MELEERANGE
constexpr int WAKEUPRANGE =     (64*FRACUNIT);
constexpr int SNEAKRANGE =      (128*FRACUNIT);

// MAXRADIUS is for precalculated sector block boxes the spider demon
// is larger, but we do not have any moving sectors nearby
constexpr int MAXRADIUS =       (32*FRACUNIT);

//e6y
constexpr int STAIRS_UNINITIALIZED_CRUSH_FIELD_VALUE = -2;

constexpr int BF_DAMAGESOURCE = 0x01;
constexpr int BF_HORIZONTAL =   0x02;

}