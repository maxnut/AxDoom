#include "fixed.hpp"
#include "angle.hpp"

namespace doom {

Angle Fixed::toAngle() const {
    return (Angle)(((uint64_t)m_value * ANG1) >> FRACBITS);
}

float Fixed::toFloat() const {
    return (float)m_value / (float)FRACUNIT;
}

}