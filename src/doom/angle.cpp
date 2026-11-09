#include "angle.hpp"

namespace doom {

Fixed Angle::toFixed() const {
    return (Fixed)(((uint64_t)m_value << FRACBITS) / ANG1);
}

}