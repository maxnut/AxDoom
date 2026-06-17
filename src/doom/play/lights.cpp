#include "lights.hpp"
#include "doom/specials.hpp"
#include "doom/game.hpp"

namespace doom {

void FireFlicker::think() {
    if (--count)
        return;

    int amount = (m_game->m_rng.random(pr_lights) & 3) * 16;

    if (sector->lightlevel - amount < minlight)
        sector->lightlevel = minlight;
    else
        sector->lightlevel = maxlight - amount;

    count = 4;
    m_game->m_dirtyOtherSectors.insert(sector);
}

void LightFlash::think() {
    if (--count)
        return;

    if (sector->lightlevel == maxlight) {
        sector->lightlevel = minlight;
        count = (m_game->m_rng.random(pr_lights) & mintime) + 1;
    } else {
        sector->lightlevel = maxlight;
        count = (m_game->m_rng.random(pr_lights) & maxtime) + 1;
    }

    m_game->m_dirtyOtherSectors.insert(sector);
}

void Strobe::think() {
    if (--count)
        return;

    if (sector->lightlevel == minlight) {
        sector->lightlevel = maxlight;
        count = brighttime;
    } else {
        sector->lightlevel = minlight;
        count = darktime;
    }

    m_game->m_dirtyOtherSectors.insert(sector);
}

void Glow::think() {
    switch (direction) {
    case -1:
        // light dims
        sector->lightlevel -= GLOWSPEED;
        if (sector->lightlevel <= minlight) {
            sector->lightlevel += GLOWSPEED;
            direction = 1;
        }
        break;

    case 1:
        // light brightens
        sector->lightlevel += GLOWSPEED;
        if (sector->lightlevel >= maxlight) {
            sector->lightlevel -= GLOWSPEED;
            direction = -1;
        }
        break;
    }
    m_game->m_dirtyOtherSectors.insert(sector);
}

}