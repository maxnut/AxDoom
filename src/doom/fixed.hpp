#pragma once

#include <climits>
#include <cstdint>
#include <cstdlib>

namespace doom {

class Angle;

constexpr int FRACBITS = 16;
constexpr int FRACUNIT = (1<<FRACBITS);

class Fixed {
public:
    Fixed() = default;
    Fixed(int value) : m_value(value) {}

    operator int() const { return m_value; }

    Fixed operator+=(const Fixed& other) { return m_value += other.m_value; }
    Fixed operator-=(const Fixed& other) { return m_value -= other.m_value; }

    static Fixed mul(Fixed f1, Fixed f2) {
        return (int)((int64_t) f1.m_value * f2.m_value >> FRACBITS);
    }

    static int64_t mul64(int64_t a, int64_t b) {
        return a * b >> FRACBITS;
    }

    static Fixed div(Fixed a, Fixed b) {
        return (std::abs(a)>>14) >= std::abs(b) ? ((a^b)>>31) ^ INT_MAX :
            (int)(((int64_t) a << FRACBITS) / b);
    }

    static Fixed mod(Fixed a, Fixed b) {
        if (b & (b-1)) {
            Fixed r = a % b;
            return ((r<0) ? Fixed(r+b) : r);
        } else {
            return (a & (b-1));
        }
    }

    static Fixed scale(Fixed a, Fixed b, Fixed c) {
        return (int)(((int64_t)a*b)/c);
    }

    Angle toAngle() const;
    float toFloat() const {
        return (float)m_value * (1.f / 65536.f);
    }
    double toDouble() const {
        return (double)m_value * (1.0 / 65536.0);
    }

public:
    int m_value;
};

}