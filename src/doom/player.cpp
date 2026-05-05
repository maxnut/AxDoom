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

void Player::dropWeapon() {
    Statenum newstate;
    // if (powers[pw_weaponlevel2]) {
    //     newstate = wpnlev2info[player->readyweapon].downstate;
    // }
    // else if (pclass){
    //     newstate = hexen_weaponinfo[player->readyweapon][player->pclass].downstate;
    // }
    // else {
        newstate = (Statenum)m_game->m_weaponInfo[readyweapon].downstate;
    // }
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

void Player::kill(Mobj* source) {
    if(!source) {
        frags[m_game->getPlayerID(this)]++;
    }

    flags &= ~MF_SOLID;
    flags2 &= ~MF2_FLY;
    powers[pw_flight] = 0;
    powers[pw_weaponlevel2] = 0;
    playerstate = PST_DEAD;
    dropWeapon();
    if (flags2 & MF2_FIREDAMAGE) {                       // Player flame death
        switch (pclass) {
            case PCLASS_NULL: // heretic
                setState(HERETIC_S_PLAY_FDTH1);
                return;
            case PCLASS_FIGHTER:
                // S_StartMobjSound(target, hexen_sfx_player_fighter_burn_death);
                setState(HEXEN_S_PLAY_F_FDTH1);
                return;
            case PCLASS_CLERIC:
                // S_StartMobjSound(target, hexen_sfx_player_cleric_burn_death);
                setState(HEXEN_S_PLAY_C_FDTH1);
                return;
            case PCLASS_MAGE:
                // S_StartMobjSound(target, hexen_sfx_player_mage_burn_death);
                setState(HEXEN_S_PLAY_M_FDTH1);
                return;
            default:
                break;
        }
    }
    if (target->flags2 & MF2_ICEDAMAGE) {
        // Player ice death
        flags &= ~(7 << MF_TRANSSHIFT);     //no translation
        flags |= MF_ICECORPSE;
        switch (pclass) {
            case PCLASS_FIGHTER:
                setState(HEXEN_S_FPLAY_ICE);
                return;
            case PCLASS_CLERIC:
                setState(HEXEN_S_CPLAY_ICE);
                return;
            case PCLASS_MAGE:
                setState(HEXEN_S_MPLAY_ICE);
                return;
            case PCLASS_PIG:
                setState(HEXEN_S_PIG_ICE);
                return;
            default:
                break;
        }
    }

    // if (target->player == &players[consoleplayer] && automap_active)
    //   AM_Stop(true);    // don't die in auto map; switch view prior to dying

    Mobj::kill(source);
}

void Player::dealDamagePlayer(Mobj* inflictor, Mobj* source, int& damage) {
    // end of game hell hack
    if (!m_game->isRaven() && target->subsector->sector->special == 11 && damage >= target->health) {
        damage = target->health - 1;
    }

    // Below certain threshold,
    // ignore damage in GOD mode, or with INVUL power.
    // killough 3/26/98: make god mode 100% god mode in non-compat mode

    if (
      !m_game->isHexen() &&
      (damage < 1000 /*|| (!comp[comp_god] && (cheats & CF_GODMODE))*/) &&
      (cheats & CF_GODMODE || powers[pw_invulnerability])
    ) {
        return;
    }

    // if(m_game->isHexen()) {
    //     int i;
    //     int saved;
    //     Fixed savedPercent = pclass[pclass].auto_armor_save
    //                             + armorpoints[ARMOR_ARMOR]
    //                             + armorpoints[ARMOR_SHIELD]
    //                             + armorpoints[ARMOR_HELMET]
    //                             + armorpoints[ARMOR_AMULET];
    //     if (savedPercent)
    //     {                       // armor absorbed some damage
    //         if (savedPercent > 100 * FRACUNIT)
    //         {
    //         savedPercent = 100 * FRACUNIT;
    //         }
    //         for (i = 0; i < NUMARMOR; i++)
    //         {
    //         if (armorpoints[i])
    //         {
    //             armorpoints[i] -= FixedDiv(
    //             FixedMul(damage << FRACBITS, pclass[pclass].armor_increment[i]),
    //             300 * FRACUNIT
    //             );
    //             if (armorpoints[i] < 2 * FRACUNIT)
    //             {
    //             armorpoints[i] = 0;
    //             }
    //         }
    //         }
    //         saved = FixedDiv(
    //         FixedMul(damage << FRACBITS, savedPercent),
    //         100 * FRACUNIT
    //         );
    //         if (saved > savedPercent * 2)
    //         {
    //         saved = savedPercent * 2;
    //         }
    //         damage -= saved >> FRACBITS;
    //     }
    // }
    // else
    // {
        if (armortype) {
            int saved;

            if (m_game->isHeretic()) {
                saved = armortype == 1 ? (damage >> 1) : (damage >> 1) + (damage >> 2);
            }
            else {
                saved = armortype == 1 ? damage / 3 : damage / 2;
            }

            if (armorpoints[ARMOR_ARMOR] <= saved) {
                // armor is used up
                saved = armorpoints[ARMOR_ARMOR];
                armortype = 0;
            }
            armorpoints[ARMOR_ARMOR] -= saved;
            damage -= saved;
        }
    // }

    // if (
    //   raven &&
    //   damage >= health &&
    //   (skill_info.flags & SI_AUTO_USE_HEALTH || deathmatch) &&
    //   !chickenTics && !morphTics
    // )
    // {                       // Try to use some inventory health
    //   P_AutoUseHealth(player, damage - health + 1);
    // }

    attacker = std::static_pointer_cast<Mobj>(source->shared_from_this());
    damagecount += damage;  // add damage after armor / invuln

    if (damagecount > 100) damagecount = 100;  // teleport stomp does 10k points...

    // if (raven && player == &players[consoleplayer])
    // {
    //   SB_PaletteFlash(false);
    // }
}

}