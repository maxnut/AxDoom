#include "doom/math.hpp"
#include "doom/game.hpp"

namespace doom {

Angle Game::pointToAngleSlope(Fixed x1, Fixed y1, Fixed x, Fixed y, SlopeDivFn fn) {
    return (y -= y1, (x -= x1) || y) ?
        x >= 0 ?
        y >= 0 ?
            (x > y) ? m_tanToAngle[fn(y,x)].m_value :                      // octant 0
                    ANG90-1-m_tanToAngle[fn(x,y)] :                // octant 1
            x > (y = -y) ? 0-m_tanToAngle[fn(y,x)] :               // octant 8
                        ANG270+m_tanToAngle[fn(x,y)] :          // octant 7
        y >= 0 ? (x = -x) > y ? ANG180-1-m_tanToAngle[fn(y,x)] : // octant 3
                                ANG90 + m_tanToAngle[fn(x,y)] :    // octant 2
            (x = -x) > (y = -y) ? ANG180+m_tanToAngle[fn(y,x)] :   // octant 4
                                ANG270-1-m_tanToAngle[fn(x,y)] : // octant 5
        0;
}

Angle Game::pointToAngle2(Fixed x1, Fixed y1, Fixed x, Fixed y) {
    return pointToAngleSlope(x1, y1, x, y, slopeDiv);
}

Angle Game::pointToAngleEx(Fixed x, Fixed y) {
    return pointToAngleEx2(m_viewX, m_viewY, x, y);
}

Angle Game::pointToAngleEx2(Fixed x1, Fixed y1, Fixed x, Fixed y) {
    // [crispy] fix overflows for very long distances
    int64_t y_viewy = (int64_t)y - y1;
    int64_t x_viewx = (int64_t)x - x1;

    // [crispy] the worst that could happen is e.g. INT_MIN-INT_MAX = 2*INT_MIN
    if (x_viewx < INT_MIN || x_viewx > INT_MAX ||y_viewy < INT_MIN || y_viewy > INT_MAX) {
        // [crispy] preserving the angle by halfing the distance in both directions
        x = (int)(x_viewx / 2 + x1);
        y = (int)(y_viewy / 2 + y1);
    }

    return pointToAngleSlope(x1, y1, x, y, slopeDiv);
}

int slopeDiv(unsigned int num, unsigned int den) {
    unsigned ans;

    if (den < 512)
        return SLOPERANGE;
    ans = (num<<3)/(den>>8);
    return ans <= SLOPERANGE ? ans : SLOPERANGE;
}

// [crispy] catch SlopeDiv overflows, only used in rendering
int slopeDivEx(unsigned int num, unsigned int den) {
    uint64_t ans;
    if (den < 512)
        return SLOPERANGE;
    ans = ((uint64_t)num<<3)/(den>>8);
    return ans <= SLOPERANGE ? (int)ans : SLOPERANGE;
}

Fixed approxDistance(Fixed dx, Fixed dy) {
    dx = std::abs(dx);
    dy = std::abs(dy);
    if (dx < dy) {
        return dx+dy-(dx>>1);
    }
    return dx+dy-(dy>>1);
}

}