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

    if (pendingweapon == wp_nochange)
        pendingweapon = readyweapon;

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
        newstate = weaponinfo[pendingweapon].upstate;
    // }

    pendingweapon = wp_nochange;
    // killough 12/98: prevent pistol from starting visibly at bottom of screen:
    psprites[ps_weapon].sy =
        m_game.hasMBFFeatures() ? WEAPONBOTTOM + FRACUNIT * 2 : WEAPONBOTTOM;

    // P_SetPsprite(player, ps_weapon, newstate);
}

}