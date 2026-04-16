#include "angle.hpp"
#include "game.hpp"

namespace doom {

Fixed Angle::toFixed() const {
    return (Fixed)(((uint64_t)m_value << FRACBITS) / ANG1);
}

Fixed Angle::toSlope(const Game& game) const {
  if (m_value > ANG90) return game.m_fineTangent[0];
  else if (-m_value > ANG90) return game.m_fineTangent[FINEANGLES / 2 - 1];
  else return game.m_fineTangent[(ANG90 - m_value) >> ANGLETOFINESHIFT];
}

}