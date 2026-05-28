#pragma once

#include "doom/map_types.hpp"

namespace doom {

constexpr int XC_JUMP   = 0x01;
constexpr int XC_SAVE   = 0x02;
constexpr int XC_LOAD   = 0x04;
constexpr int XC_GOD    = 0x08;
constexpr int XC_NOCLIP = 0x10;
constexpr int XC_LOOK   = 0x20;
constexpr int XC_LOOK_RESET = -32768;

struct ExCmd {
  byte actions = 0;
  byte save_slot = 0;
  byte load_slot = 0;
  signed short look = 0;
};

/* The data sampled per tick (single player)
 * and transmitted to other peers (multiplayer).
 * Mainly movements/button commands per game tick,
 * plus a checksum for internal state consistency.
 * CPhipps - explicitely signed the elements, since they have to be signed to work right
 */
struct TicCmd {
  signed char forwardmove = 0;  /* *2048 for move       */
  signed char sidemove = 0; /* *2048 for move       */
  signed short  angleturn = 0;  /* <<16 for angle delta */
  byte  buttons = 0;

  // heretic
  byte lookfly = 0; // look/fly up/down/centering
  byte arti = 0;    // artitype_t to use

  // dsda extension
  ExCmd ex{};
};

}