#pragma once

#include "doom/fixed.hpp"

#include <array>
#include <climits>

namespace doom {

enum {
    BOXTOP = 0,
    BOXBOTTOM = 1,
    BOXLEFT = 2,
    BOXRIGHT = 3
};

class BoundingBox {
public:
    Fixed& operator[](size_t idx) {
        return m_box[idx];
    }

    Fixed operator[](size_t idx) const {
        return m_box[idx];
    }

    bool operator==(const BoundingBox& other) const {
        return m_box == other.m_box;
    }

    void clear() {
        m_box[BOXTOP] = m_box[BOXRIGHT] = INT_MIN;
        m_box[BOXBOTTOM] = m_box[BOXLEFT] = INT_MAX;
    }

    void add(Fixed x, Fixed y) {
        if (x < m_box[BOXLEFT]) m_box[BOXLEFT] = x;
        else if (x > m_box[BOXRIGHT]) m_box[BOXRIGHT] = x;

        if ( y < m_box[BOXBOTTOM]) m_box[BOXBOTTOM] = y;
        else if (y > m_box[BOXTOP]) m_box[BOXTOP] = y;
    }

public:
    std::array<Fixed, 4> m_box{};
};

}