#pragma once

#include "doom/manager.hpp"

namespace doom {

class CheatsManager : public Manager {
public:
    CheatsManager(Game* game) : Manager(game) {}

    void tick() {};

    void massacre();
    void keys();
    void fullAmmo();
    void kfa();
    void noclip();
};

}