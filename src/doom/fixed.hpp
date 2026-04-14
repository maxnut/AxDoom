#pragma once

#include <cstdint>

using Angle = unsigned;

constexpr int FRACBITS = 16;
constexpr int FRACUNIT = (1<<FRACBITS);

struct Fixed {
public:
    Fixed() = default;
    Fixed(int value) : m_value(value) {}

    Fixed operator*(const Fixed& other) {
        return (int)((int64_t) m_value*other.m_value >> FRACBITS);
    }

    operator int() const { return m_value; }

public:
    int m_value;
};