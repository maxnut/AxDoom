#pragma once

#include "doom/mobj.hpp"
#include "doom/save.hpp"
#include "thinker.hpp"

namespace doom {

constexpr int PUSH_FACTOR = 7;

class Friction : public Thinker {
public:
    Friction(Game* game)
        : Thinker(game) {}

    void think() override;

    T_BEGIN(Friction);
    int friction = 0; // friction value (E800 = normal)
    int movefactor = 0; // inertia factor when adding to momentum
    int affectee = 0; // Number of affected sector
    T_END(Friction);
};

class Pusher : public Thinker {
public:
    Pusher(Game* game)
        : Thinker(game) {}

    void think() override;

public:
    T_BEGIN(Pusher);
    MobjHandle source = nullptr; // Point source if point pusher
    enum class Type {
        p_push,
        p_pull,
        p_wind,
        p_current,
    } type{};
    int x_mag = 0; // X Strength
    int y_mag = 0; // Y Strength
    int magnitude = 0; // Vector strength for point pusher
    int radius = 0; // Effective radius for point pusher
    int x = 0; // X of point source if point pusher
    int y = 0; // Y of point source if point pusher
    int affectee = 0; // Number of affected sector
    T_END(Pusher);
};

}