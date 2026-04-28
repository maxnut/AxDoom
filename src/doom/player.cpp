#include "player.hpp"
#include "doom/game.hpp"

namespace doom {

constexpr int LOWERSPEED   = (FRACUNIT*6);
constexpr int RAISESPEED   = (FRACUNIT*6);
constexpr int WEAPONBOTTOM = (FRACUNIT*128);
constexpr int WEAPONTOP    = (FRACUNIT*32);

void Player::setupPsprites() {
    for (size_t i = 0; i < NUMPSPRITES; i++) {
        psprites[i].state = nullptr;
    }

    pendingweapon = readyweapon;
    bringUpWeapon();
}

void Player::bringUpWeapon() {
    Statenum newstate;

    if (pendingweapon == wp_nochange) {
        pendingweapon = readyweapon;
    }

    // if (pendingweapon == g_wp_chainsaw)
    //     S_StartMobjSound(mo, g_sfx_sawup);

    // if (pendingweapon >= NUMWEAPONS)
    //     lprintf(LO_WARN, "P_BringUpWeapon: weaponinfo overrun has occurred.\n");

    // if (pclass) {
    //     if (pclass == PCLASS_FIGHTER && pendingweapon == wp_second && ammo[MANA_1]) {
    //         newstate = HEXEN_S_FAXEUP_G;
    //     }
    //     else {
    //         newstate = hexen_weaponinfo[pendingweapon][pclass].upstate;
    //     }
    // }
    // else if (powers[pw_weaponlevel2])
    // {
    //     newstate = wpnlev2info[pendingweapon].upstate;
    // }
    // else
    // {
        newstate = (Statenum)m_game->m_weaponInfo[pendingweapon].upstate;
    // }

    pendingweapon = wp_nochange;
    // killough 12/98: prevent pistol from starting visibly at bottom of screen:
    psprites[ps_weapon].sy = m_game->hasMBFFeatures() ? WEAPONBOTTOM + FRACUNIT * 2 : WEAPONBOTTOM;

    setPsprite(ps_weapon, newstate);
}

void Player::setPsprite(int position, Statenum stnum) {
    setPspritePtr(psprites[position], stnum);
}

void Player::setPspritePtr(PspDef& psp, Statenum stnum) {
    do {
        if (!stnum) {
            // object removed itself
            psp.state = nullptr;
            break;
        }

        State* state = &m_game->m_states[stnum];
        psp.state = state;
        psp.tics = state->m_tics;        // could be 0

        if (m_game->isHexen()) {
            if (state->m_misc1) {                       // Set coordinates.
                psp.sx = state->m_misc1 << FRACBITS;
            }
            if (state->m_misc2) {
                psp.sy = state->m_misc2 << FRACBITS;
            }
        }
        else if (state->m_misc1) {
        // coordinate set
            psp.sx = state->m_misc1 << FRACBITS;
            psp.sy = state->m_misc2 << FRACBITS;
        }

        // Call action routine.
        // Modified handling.
        if (state->m_action.pspFn) {
            state->m_action.pspFn(*this, psp);
            if (!psp.state) break;
        }
        stnum = psp.state->m_nextState;
    }
    while (!psp.tics);     // an initial state of 0 could cycle through
}

void Player::setInitialInventory() {
    if (m_game->isHexen()) {
        readyweapon = pendingweapon = wp_first;
        weaponowned[wp_first] = true;
    }
    else
    {
        readyweapon = pendingweapon = m_game->m_wpPistol;
        weaponowned[m_game->m_wpFist] = true;
        weaponowned[m_game->m_wpPistol] = true;
        if(m_game->isHeretic()) ammo[am_goldwand] = 50;
        else ammo[am_clip] = m_game->m_initialBullets;
    }

    for (size_t i = 0; i < NUMAMMO; i++)
        maxammo[i] = m_game->m_maxAmmo[i];
}

}