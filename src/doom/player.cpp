#include "player.hpp"
#include "cast.hpp"
#include "doom/angle.hpp"
#include "doom/defs.hpp"
#include "doom/event.hpp"
#include "doom/game.hpp"
#include "doom/math.hpp"
#include "doom/play/map.hpp"

static const int g_recoilValues[] = {
    // phares
    10, // wp_fist
    10, // wp_pistol
    30, // wp_shotgun
    10, // wp_chaingun
    100, // wp_missile
    20, // wp_plasma
    100, // wp_bfg
    0, // wp_chainsaw
    80 // wp_supershotgun
};

namespace doom {

Fixed Player::s_bulletSlope = 0;

constexpr int LOWERSPEED = (FRACUNIT * 6);
constexpr int RAISESPEED = (FRACUNIT * 6);
constexpr int WEAPONBOTTOM = (FRACUNIT * 128);
constexpr int WEAPONTOP = (FRACUNIT * 32);
constexpr int MAXBOB = 0x100000;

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

    assert(pendingweapon != wp_nochange);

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
        psp.tics = state->m_tics; // could be 0

        if (m_game->isHexen()) {
            if (state->m_misc1) { // Set coordinates.
                psp.sx = state->m_misc1 << FRACBITS;
            }
            if (state->m_misc2) {
                psp.sy = state->m_misc2 << FRACBITS;
            }
        } else if (state->m_misc1) {
            // coordinate set
            psp.sx = state->m_misc1 << FRACBITS;
            psp.sy = state->m_misc2 << FRACBITS;
        }

        // Call action routine.
        // Modified handling.
        if (state->m_action.pspFn) {
            state->m_action.pspFn(*this, psp);
            if (!psp.state)
                break;
        }
        stnum = psp.state->m_nextState;
    } while (!psp.tics); // an initial state of 0 could cycle through
}

void Player::setInitialInventory() {
    if (m_game->isHexen()) {
        readyweapon = pendingweapon = wp_first;
        weaponowned[wp_first] = true;
    } else {
        readyweapon = pendingweapon = m_game->m_wpPistol;
        weaponowned[m_game->m_wpFist] = true;
        weaponowned[m_game->m_wpPistol] = true;
        if (m_game->isHeretic())
            ammo[am_goldwand] = 50;
        else
            ammo[am_clip] = m_game->m_initialBullets;
    }

    for (size_t i = 0; i < NUMAMMO; i++)
        maxammo[i] = m_game->m_maxAmmo[i];
}

void Player::kill(Mobj* source) {
    if (!source) {
        frags[m_game->getPlayerID(this)]++;
    }

    flags &= ~MF_SOLID;
    flags2 &= ~MF2_FLY;
    powers[pw_flight] = 0;
    powers[pw_weaponlevel2] = 0;
    playerstate = PST_DEAD;
    dropWeapon();
    if (flags2 & MF2_FIREDAMAGE) { // Player flame death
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
        flags &= ~(7 << MF_TRANSSHIFT); //no translation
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
    if (!m_game->isRaven() && subsector->sector->special == 11 && damage >= health) {
        damage = health - 1;
    }

    // Below certain threshold,
    // ignore damage in GOD mode, or with INVUL power.
    // killough 3/26/98: make god mode 100% god mode in non-compat mode

    if (!m_game->isHexen() && (damage < 1000 /*|| (!comp[comp_god] && (cheats & CF_GODMODE))*/) &&
        (cheats & CF_GODMODE || powers[pw_invulnerability])) {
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
    //             Fixed::mul(damage << FRACBITS, pclass[pclass].armor_increment[i]),
    //             300 * FRACUNIT
    //             );
    //             if (armorpoints[i] < 2 * FRACUNIT)
    //             {
    //             armorpoints[i] = 0;
    //             }
    //         }
    //         }
    //         saved = FixedDiv(
    //         Fixed::mul(damage << FRACBITS, savedPercent),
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
        } else {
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

    attacker = source->ref();
    damagecount += damage; // add damage after armor / invuln

    if (damagecount > 100)
        damagecount = 100; // teleport stomp does 10k points...

    // if (raven && player == &players[consoleplayer])
    // {
    //   SB_PaletteFlash(false);
    // }
}

void Player::bob(Angle angle, Fixed move) {
    if (!m_game->hasMBFFeatures() /*&& !prboom_comp[PC_PRBOOM_FRICTION].state TODO prboom comp*/)
        return;
    playerMomx += Fixed::mul(move, m_game->m_fineCosine[angle.m_value >>= ANGLETOFINESHIFT]);
    playerMomy += Fixed::mul(move, m_game->m_fineSine[angle]);
}

void Player::forwardThrust(Angle angle, Fixed move) {
    angle.m_value >>= ANGLETOFINESHIFT;

    if ((flags & MF_FLY) && pitch != 0) {
        Angle pit = pitch >> ANGLETOFINESHIFT;
        Fixed zpush = Fixed::mul(move, m_game->m_fineSine[pit]);
        momz -= zpush;
        move = Fixed::mul(move, m_game->m_fineCosine[pit]);
    }
    m_game->m_mapFormat->playerThrust(this, angle, move);
}

void Player::thrust(Angle angle, Fixed move) {
    angle.m_value >>= ANGLETOFINESHIFT;
    m_game->m_mapFormat->playerThrust(this, angle, move);
}

void Player::handleExCmdLook() {
    int look = cmd.ex.look;
    if (look) {
        if (look == XC_LOOK_RESET) {
            pitch = 0;
        } else {
            pitch.m_value += look << 16;
            m_game->checkPitch((signed int*)&pitch.m_value);
        }
    }
}

Angle Player::getPitch() const {
    return m_game->m_freeAim ? Angle(pitch) : Angle(-(Angle)(lookdir * ANG1 / M_PI));
}

void Player::move() {
    // handleExCmdLook();
    int look = cmd.ex.look;
    if (look) {
        if (look == XC_LOOK_RESET) {
            pitch = 0;
        } else {
            pitch.m_value += look << 16;
            m_game->checkPitch((signed int*)&pitch.m_value);
        }
    }

    // if (m_game->isRaven()) return Raven_P_MovePlayer(player);

    angle.m_value += cmd.angleturn << 16;

    // if (demo_smoothturns && player == &players[displayplayer]) {
    //     R_SmoothPlaying_Add(cmd->angleturn << 16);
    // }

    m_onGround = (z <= floorz || flags2 & MF2_ONMOBJ);

    if ((flags & MF_FLY) && this == m_game->m_playerInfo[m_game->m_consolePlayer].m_player && m_game->m_upmove != 0) {
        momz = m_game->m_upmove << 8;
    }

    // killough 10/98:
    //
    // We must apply thrust to the player and bobbing separately, to avoid
    // anomalies. The thrust applied to bobbing is always the same strength on
    // ice, because the player still "works just as hard" to move, while the
    // thrust applied to the movement varies with 'movefactor'.

    //e6y
    if ((!m_game->hasDemoCompatibility() &&
         !m_game->hasMBFFeatures() /* && !prboom_comp[PC_PRBOOM_FRICTION].state TODO prboom comp */) ||
        (cmd.forwardmove | cmd.sidemove)) // killough 10/98
    {
        if (m_onGround || flags & MF_BOUNCES || (flags & MF_FLY)) // killough 8/9/98
        {
            int friction, movefactor = m_game->m_map.getMoveFactor(this, &friction);

            // killough 11/98:
            // On sludge, make bobbing depend on efficiency.
            // On ice, make it depend on effort.

            int bobfactor = friction < ORIG_FRICTION ? movefactor : ORIG_FRICTION_FACTOR;

            if (m_game->m_mapFormat->zdoom && !movefactor)
                bobfactor = movefactor;

            if (cmd.forwardmove) {
                bob(angle, cmd.forwardmove * bobfactor);
                forwardThrust(angle, cmd.forwardmove * movefactor);
            }

            if (cmd.sidemove) {
                bob(angle - ANG90, cmd.sidemove * bobfactor);
                thrust(angle - ANG90, cmd.sidemove * movefactor);
            }
        } /*else if (map_info.air_control) {
            int friction, movefactor = P_GetMoveFactor(mo, &friction);

            movefactor = Fixed::mul(movefactor, map_info.air_control);

            if (cmd.forwardmove) {
                P_Bob(player, mo->angle, cmd.forwardmove * movefactor);
                P_Thrust(player, player->mo->angle, cmd.forwardmove * movefactor);
            }

            if (cmd.sidemove) {
                P_Bob(player, mo->angle - ANG90, cmd.sidemove * movefactor);
                P_Thrust(player, player->mo->angle - ANG90, cmd.sidemove * movefactor);
            }
        } TODO map info mapinfo */
        if (state == &m_game->m_states[S_PLAY])
            setState(S_PLAY_RUN1);
    }
}

void Player::calcHeight() {
    // Regular movement bobbing
    // (needs to be calculated for gun swing
    // even if not on ground)
    // OPTIMIZE: tablify angle
    // Note: a LUT allows for effects
    //  like a ramp with low health.

    /* killough 10/98: Make bobbing depend only on player-applied motion.
   *
   * Note: don't reduce bobbing here if on ice: if you reduce bobbing here,
   * it causes bobbing jerkiness when the player moves from ice to non-ice,
   * and vice-versa.
   */

    m_bob = 0;

    if ((flags & MF_FLY) && !m_onGround) {
        m_bob = FRACUNIT / 2;
    }

    if (m_game->hasMBFFeatures()) {
        if (m_game->m_playerBobbing) {
            m_bob = (Fixed::mul(playerMomx, playerMomx) + Fixed::mul(playerMomy, playerMomy)) >> 2;
        }
    } else {
        if (m_game->hasDemoCompatibility() ||
            m_game->m_playerBobbing /* || prboom_comp[PC_FORCE_INCORRECT_BOBBING_IN_BOOM].state TODO prboom comp*/) {
            m_bob = (Fixed::mul(momx, momx) + Fixed::mul(momy, momy)) >> 2;
        }
    }

    //e6y
    if (/*!prboom_comp[PC_PRBOOM_FRICTION].state && */ m_game->m_compLevel >= boom_202_compatibility &&
        m_game->m_compLevel <= lxdoom_1_compatibility && friction > ORIG_FRICTION) // ice?
    {
        if (m_bob > (MAXBOB >> 2))
            m_bob = MAXBOB >> 2;
    } else {
        if (m_bob > MAXBOB)
            m_bob = MAXBOB;
    }

    if (flags2 & MF2_FLY && !m_onGround) {
        m_bob = FRACUNIT / 2;
    }

    if (!m_onGround && !m_game->isRaven()) {
        viewz = z + m_game->m_viewHeight;

        if (viewz > ceilingz - 4 * FRACUNIT)
            viewz = ceilingz - 4 * FRACUNIT;

        return;
    }

    int angle = (FINEANGLES / 20 * m_game->m_playManager.m_levelTime) & FINEMASK;
    // Fixed bob = m_bob * dsda_ViewBob() / 4;
    Fixed bob = m_bob * 3.0 / 4;
    bob = Fixed::mul(bob / 2, m_game->m_fineSine[angle]);

    // move viewheight

    if (playerstate == PST_LIVE) {
        viewheight += deltaviewheight;

        if (viewheight > m_game->m_viewHeight) {
            viewheight = m_game->m_viewHeight;
            deltaviewheight = 0;
        }

        if (viewheight < m_game->m_viewHeight / 2) {
            viewheight = m_game->m_viewHeight / 2;
            if (deltaviewheight <= 0)
                deltaviewheight = 1;
        }

        if (deltaviewheight) {
            deltaviewheight += FRACUNIT / 4;
            if (!deltaviewheight)
                deltaviewheight = 1;
        }
    }

    if (chickenTics || morphTics) {
        viewz = z + viewheight - (20 * FRACUNIT);
    } else {
        viewz = z + viewheight + bob;
    }

    if (playerstate != PST_DEAD && z <= floorz) {
        if (floorclip)
            viewz -= floorclip;
        else if (flags2 & MF2_FEETARECLIPPED)
            viewz -= FOOTCLIPSIZE;
    }

    if (viewz > ceilingz - 4 * FRACUNIT)
        viewz = ceilingz - 4 * FRACUNIT;

    if (m_game->isHeretic() && viewz < floorz + 4 * FRACUNIT)
        viewz = floorz + 4 * FRACUNIT;
}

void Player::inSpecialSector() {
    Sector* sector = subsector->sector;
    if (z != sector->floorheight)
        return;
    m_game->m_mapFormat->playerInSpecialSector(this, sector);
}

void Player::onSpecialFlat(int floorType) {
    if (z != floorz)
        return;
    switch (floorType) {
    default:
        break;
    case FLOOR_LAVA: {
        if (!(m_game->m_playManager.m_levelTime & 31)) {
            // TODO lava inflictor
            dealDamage(nullptr, nullptr, 10);
            // S_StartMobjSound(player->mo, hexen_sfx_lava_sizzle);
        }
        break;
    }
    }
}

void Player::movePsprites() {
    for (size_t i = 0; i < psprites.size(); i++) {
        auto& psp = psprites[i];
        if (psp.state && psp.tics != -1 && !--psp.tics) {
            setPsprite(i, psp.state->m_nextState);
        }
    }

    psprites[ps_flash].sx = psprites[ps_weapon].sx;
    psprites[ps_flash].sy = psprites[ps_weapon].sy;
}

void Player::playerThink() {
    WeaponType newweapon;
    int floorType;

    if (m_game->m_movementSmooth) {
        prev_viewz = viewz;
        // prev_viewangle = R_SmoothPlaying_Get(player); TODO smooth playing
        prev_viewangle = angle;
        prev_viewpitch = getPitch();

        if (m_game->m_playerInfo[m_game->m_displayPlayer].m_player == this) {
            m_game->resetWalkcam();
        }
    }

    // killough 2/8/98, 3/21/98:
    if (cheats & CF_NOCLIP)
        flags |= MF_NOCLIP;
    else
        flags &= ~MF_NOCLIP;

    // chain saw run forward

    if (flags & MF_JUSTATTACKED) {
        cmd.angleturn = 0;
        cmd.forwardmove = 0xc800 / 512;
        cmd.sidemove = 0;
        flags &= ~MF_JUSTATTACKED;
    }

    if (m_game->isHexen())
        worldTimer++;

    if (playerstate == PST_DEAD) {
        // P_DeathThink(player);
        return;
    }

    // if (chickenTics) {
    //     P_ChickenPlayerThink(player);
    // }

    if (jumpTics) {
        jumpTics--;
    }

    // if (morphTics) {
    //     P_MorphPlayerThink(player);
    // }

    // Move around.
    // Reactiontime is used to prevent movement
    //  for a bit after a teleport.

    if (reactiontime)
        reactiontime--;
    else {
        move();

        if (m_game->isHexen()) {
            if (powers[pw_speed] && !(m_game->m_playManager.m_levelTime & 1) &&
                approxDistance(momx, momy) > 12 * FRACUNIT) {
                auto speedMo = m_game->m_playManager.spawnMobj(x, y, z, HEXEN_MT_PLAYER_SPEED);
                if (speedMo) {
                    speedMo->angle = angle;
                    int playerNum = m_game->getPlayerID(this);
                    if (pclass == PCLASS_FIGHTER) {
                        // The first type should be blue, and the
                        // third should be the Fighter's original gold color
                        if (playerNum == 0) {
                            speedMo->flags |= 2 << MF_TRANSSHIFT;
                        } else if (playerNum != 2) {
                            speedMo->flags |= playerNum << MF_TRANSSHIFT;
                        }
                    } else if (playerNum) { // Set color translation bits for player sprites
                        speedMo->flags |= playerNum << MF_TRANSSHIFT;
                    }
                    speedMo->target = this->ref();
                    speedMo->special1.i = pclass;
                    if (speedMo->special1.i > 2) {
                        speedMo->special1.i = 0;
                    }
                    speedMo->spritenum = spritenum;
                    speedMo->floorclip = floorclip;
                    if (this == m_game->m_playerInfo[m_game->m_consolePlayer].m_player) {
                        speedMo->flags2 |= MF2_DONTDRAW;
                    }
                }
            }
        }
    }

    calcHeight(); // Determines view height and bobbing

    // Determine if there's anything about the sector you're in that's
    // going to affect you, like painful floors.

    if (subsector->sector->isSpecialSector())
        inSpecialSector();

    if (m_game->isHexen()) {
        if ((floorType = getFloorType()) != FLOOR_SOLID) {
            onSpecialFlat(floorType);
        }

        // TODO sound
        // switch (pclass) {
        // case PCLASS_FIGHTER:
        //     if (momz <= -35 * FRACUNIT && momz >= -40 * FRACUNIT && !morphTics &&
        //         !S_GetSoundPlayingInfo(mo, hexen_sfx_player_fighter_falling_scream)) {
        //         S_StartMobjSound(mo, hexen_sfx_player_fighter_falling_scream);
        //     }
        //     break;
        // case PCLASS_CLERIC:
        //     if (momz <= -35 * FRACUNIT && momz >= -40 * FRACUNIT && !morphTics &&
        //         !S_GetSoundPlayingInfo(mo, hexen_sfx_player_cleric_falling_scream)) {
        //         S_StartMobjSound(mo, hexen_sfx_player_cleric_falling_scream);
        //     }
        //     break;
        // case PCLASS_MAGE:
        //     if (momz <= -35 * FRACUNIT && momz >= -40 * FRACUNIT && !morphTics &&
        //         !S_GetSoundPlayingInfo(mo, hexen_sfx_player_mage_falling_scream)) {
        //         S_StartMobjSound(mo, hexen_sfx_player_mage_falling_scream);
        //     }
        //     break;
        // default:
        //     break;
        // }

        if (cmd.arti) { // Use an artifact
            if ((cmd.arti & AFLAG_JUMP) && m_onGround && !jumpTics) {
                if (morphTics) {
                    momz = 6 * FRACUNIT;
                } else {
                    momz = 9 * FRACUNIT;
                }
                flags2 &= ~MF2_ONMOBJ;
                jumpTics = 18;
            } else if (cmd.arti & AFLAG_SUICIDE) {
                dealDamage(nullptr, nullptr, 10000);
            }
            // TODO artifacts
            // if (cmd.arti == HEXEN_NUMARTIFACTS) { // use one of each artifact (except puzzle artifacts)
            //     int i;

            //     for (i = 1; i < hexen_arti_firstpuzzitem; i++) {
            //         P_PlayerUseArtifact(player, i);
            //     }
            // } else {
            //     P_PlayerUseArtifact(player, cmd.arti & AFLAG_MASK);
            // }
        }
    } else {
        // if (cmd.arti) { // Use an artifact
        //     if (cmd.arti == 0xff) {
        //         P_PlayerNextArtifact(player);
        //     } else {
        //         P_PlayerUseArtifact(player, cmd.arti);
        //     }
        // }
    }

    bool allowExCmd = false;
    if (allowExCmd) {
        if (cmd.ex.actions & XC_JUMP && m_onGround && !jumpTics) {
            momz = m_game->m_jump * FRACUNIT;
            flags2 &= ~MF2_ONMOBJ;
            jumpTics = 18;
        }
    }

    if (m_game->isRaven() && cmd.buttons & BT_SPECIAL) {
        cmd.buttons = 0;
    }

    // Check for weapon change.
    if (cmd.buttons & BT_CHANGE && !morphTics) {
        // The actual changing of the weapon is done
        //  when the weapon psprite can do it
        //  (read: not in the middle of an attack).

        newweapon = WeaponType((cmd.buttons & BT_WEAPONMASK) >> BT_WEAPONSHIFT);

        // killough 3/22/98: For demo compatibility we must perform the fist
        // and SSG weapons switches here, rather than in G_BuildTiccmd(). For
        // other games which rely on user preferences, we must use the latter.

        if (m_game->hasDemoCompatibility()) { // compatibility mode -- required for old demos -- killough
            //e6y
            // if (!prboom_comp[PC_ALLOW_SSG_DIRECT].state) TODO prboom comp
            newweapon = WeaponType((cmd.buttons & BT_WEAPONMASK_OLD) >> BT_WEAPONSHIFT);

            if (!m_game->isHexen()) {
                if (newweapon == m_game->m_wpFist && weaponowned[m_game->m_wpChainsaw] &&
                    (readyweapon != m_game->m_wpChainsaw || (!m_game->isHeretic() && !powers[pw_strength])))
                    newweapon = m_game->m_wpChainsaw;

                if (!m_game->isHeretic() && m_game->m_gameMode == commercial && newweapon == wp_shotgun &&
                    weaponowned[wp_supershotgun] && readyweapon != wp_supershotgun)
                    newweapon = wp_supershotgun;
            }
        }

        // killough 2/8/98, 3/22/98 -- end of weapon selection changes

        if (weaponowned[newweapon] && newweapon != readyweapon)

            // Do not go to plasma or BFG in shareware,
            //  even if cheated.

            // heretic_note: ignoring this...not sure it's worth worrying about
            if ((newweapon != wp_plasma && newweapon != wp_bfg) || (m_game->m_gameMode != shareware))
                pendingweapon = newweapon;
    }

    // check for use

    if (cmd.buttons & BT_USE) {
        if (!usedown) {
            m_game->m_map.useLines(this);
            usedown = true;
        }
    } else
        usedown = false;

    // Chicken counter
    if (chickenTics) {
        if (chickenPeck) { // Chicken attack counter
            chickenPeck -= 3;
        }
        if (!--chickenTics) { // Attempt to undo the chicken
            // P_UndoPlayerChicken(player);
        }
    }

    // Morph counter
    if (morphTics) {
        if (!--morphTics) { // Attempt to undo the pig
            // P_UndoPlayerMorph(player);
        }
    }

    // cycle psprites
    movePsprites();

    // Counters, time dependent power ups.

    // Strength counts up to diminish fade.

    if (powers[pw_strength])
        powers[pw_strength]++;

    // killough 1/98: Make idbeholdx toggle:

    if (powers[pw_invulnerability] > 0) // killough
    {
        if (pclass == PCLASS_CLERIC) {
            if (!(m_game->m_playManager.m_levelTime & 7) && flags & MF_SHADOW && !(flags2 & MF2_DONTDRAW)) {
                flags &= ~MF_SHADOW;
                if (!(flags & MF_ALTSHADOW)) {
                    flags2 |= MF2_DONTDRAW | MF2_NONSHOOTABLE;
                }
            }
            if (!(m_game->m_playManager.m_levelTime & 31)) {
                if (flags2 & MF2_DONTDRAW) {
                    if (!(flags & MF_SHADOW)) {
                        flags |= MF_SHADOW | MF_ALTSHADOW;
                    } else {
                        flags2 &= ~(MF2_DONTDRAW | MF2_NONSHOOTABLE);
                    }
                } else {
                    flags |= MF_SHADOW;
                    flags &= ~MF_ALTSHADOW;
                }
            }
        }

        if (!(--powers[pw_invulnerability])) {
            flags2 &= ~(MF2_INVULNERABLE | MF2_REFLECTIVE);
            if (pclass == PCLASS_CLERIC) {
                flags2 &= ~(MF2_DONTDRAW | MF2_NONSHOOTABLE);
                flags &= ~(MF_SHADOW | MF_ALTSHADOW);
            }
        }
    }

    if (powers[pw_minotaur])
        powers[pw_minotaur]--;

    if (powers[pw_speed])
        powers[pw_speed]--;

    if (powers[pw_invisibility] > 0) // killough
        if (!--powers[pw_invisibility])
            flags &= ~MF_SHADOW;

    if (powers[pw_infrared] > 0) // killough
        powers[pw_infrared]--;

    if (powers[pw_ironfeet] > 0) // killough
        powers[pw_ironfeet]--;

    if (powers[pw_flight] && (!m_game->isHexen() || m_game->m_netGame)) {
        if (!--powers[pw_flight]) {
            // P_PlayerEndFlight(player);
        }
    }

    if (powers[pw_weaponlevel2]) {
        if (!--powers[pw_weaponlevel2]) {
            if ((readyweapon == wp_phoenixrod) &&
                (psprites[ps_weapon].state != &m_game->m_states[HERETIC_S_PHOENIXREADY]) &&
                (psprites[ps_weapon].state != &m_game->m_states[HERETIC_S_PHOENIXUP])) {
                setPsprite(ps_weapon, HERETIC_S_PHOENIXREADY);
                ammo[am_phoenixrod] -= USE_PHRD_AMMO_2;
                refire = 0;
            } else if ((readyweapon == wp_gauntlets) || (readyweapon == wp_staff)) {
                pendingweapon = readyweapon;
            }
        }
    }

    if (damagecount)
        damagecount--;

    if (bonuscount)
        bonuscount--;

    if (hazardcount) {
        hazardcount--;
        if (!(m_game->m_playManager.m_levelTime % hazardinterval) && hazardcount > 16 * TICRATE)
            dealDamage(nullptr, nullptr, 5);
    }

    if (poisoncount && !(m_game->m_playManager.m_levelTime & 15)) {
        poisoncount -= 5;
        if (poisoncount < 0) {
            poisoncount = 0;
        }
        // P_PoisonDamage(player, poisoner, 1, true);
    }

    // Handling colormaps.
    // killough 3/20/98: reformat to terse C syntax
    if (!m_game->isRaven())
        fixedcolormap =
            /*dsda_PowerPalette() && */ (powers[pw_invulnerability] > 4 * 32 || powers[pw_invulnerability] & 8)
            ? INVERSECOLORMAP
            : powers[pw_infrared] > 4 * 32 || powers[pw_infrared] & 8;
    else {
        if (!m_game->isHexen() && powers[pw_invulnerability]) {
            if (powers[pw_invulnerability] > BLINKTHRESHOLD || (powers[pw_invulnerability] & 8)) {
                fixedcolormap = INVERSECOLORMAP;
            } else {
                fixedcolormap = 0;
            }
        } else if (powers[pw_infrared]) {
            if (powers[pw_infrared] <= BLINKTHRESHOLD) {
                if (powers[pw_infrared] & 8) {
                    fixedcolormap = 0;
                } else {
                    fixedcolormap = 1;
                }
            } else if (!(m_game->m_playManager.m_levelTime & 16) &&
                       this == m_game->m_playerInfo[m_game->m_consolePlayer].m_player) {
                if (m_game->m_newTorch) {
                    if (fixedcolormap + m_game->m_newTorchDelta > 7 || fixedcolormap + m_game->m_newTorchDelta < 1 ||
                        m_game->m_newTorch == fixedcolormap) {
                        m_game->m_newTorch = 0;
                    } else {
                        fixedcolormap += m_game->m_newTorchDelta;
                    }
                } else {
                    m_game->m_newTorch = (m_game->m_rng.mrandom() & 7) + 1;
                    m_game->m_newTorchDelta =
                        (m_game->m_newTorch == fixedcolormap) ? 0 : ((m_game->m_newTorch > fixedcolormap) ? 1 : -1);
                }
            }
        } else {
            fixedcolormap = 0;
        }
    }
}

bool Player::checkAmmo() {
    AmmoType ammo;
    int count; // Regular

    // if (m_game->isHeretic()) TODO heretic
    //     return Heretic_P_CheckAmmo(player);
    // if (m_game->isHexen()) TODO hexen
    //     return P_CheckMana(player);

    ammo = m_game->m_weaponInfo[readyweapon].ammo;
    if (m_game->isMBF21())
        count = m_game->m_weaponInfo[readyweapon].ammopershot;
    else if (readyweapon == wp_bfg) // Minimal amount for one shot varies.
        count = m_game->m_bfgCells;
    else if (readyweapon == wp_supershotgun) // Double barrel.
        count = 2;
    else
        count = 1;

    // Some do not need ammunition anyway.
    // Return if current ammunition sufficient.

    if (cheats & CF_INFINITE_AMMO || ammo == am_noammo || this->ammo[ammo] >= count)
        return true;

    // Out of ammo, pick a weapon to change to.
    //
    // killough 3/22/98: for old demos we do the switch here and now;
    // for Boom games we cannot do this, and have different player
    // preferences across demos or networks, so we have to use the
    // G_BuildTiccmd() interface instead of making the switch here.

    if (m_game->hasDemoCompatibility()) {
        // pendingweapon = P_SwitchWeapon(player); // phares TODO switchWeapon
        // Now set appropriate weapon overlay.
        // setPsprite(ps_weapon, (Statenum)m_game->m_weaponInfo[readyweapon].downstate);
    }

    return false;
}

void Player::subtractAmmo(int vanillaAmount) {
    int amount;
    AmmoType ammotype = m_game->m_weaponInfo[readyweapon].ammo;

    if (cheats & CF_INFINITE_AMMO || (m_game->isMBF21() && ammotype == am_noammo))
        return; // [XA] hmm... I guess vanilla/boom will go out of bounds then?

    if (m_game->isMBF21() && (m_game->m_weaponInfo[readyweapon].intflags & WIF_ENABLEAPS))
        amount = m_game->m_weaponInfo[readyweapon].ammopershot;
    else
        amount = vanillaAmount;

    ammo[ammotype] -= amount;

    if (m_game->isMBF21() && ammo[ammotype] < 0)
        ammo[ammotype] = 0;
}

void Player::fireWeapon() {
    Statenum newstate;

    if (!checkAmmo())
        return;

    // dsda_WatchWeaponFire(player->readyweapon);

    setState((Statenum)m_game->m_playerClasses[pclass].m_fireWeaponState);

    if (m_game->isHeretic()) {
        WeaponInfo* wpinfo;

        wpinfo = /* powers[pw_weaponlevel2] ? &wpnlev2info[0] : TODO wpnlev2 */ &m_game->m_weaponInfo[0];
        newstate = (Statenum)(refire ? wpinfo[readyweapon].holdatkstate : wpinfo[readyweapon].atkstate);
    } else if (m_game->isHexen()) {
        if (pclass == PCLASS_FIGHTER && readyweapon == wp_second && ammo[MANA_1] > 0) { // Glowing axe
            newstate = HEXEN_S_FAXEATK_G1;
        } else {
            // TODO hexen
            // newstate = refire ? hexen_weaponinfo[player->readyweapon][player->pclass].holdatkstate
            //                           : hexen_weaponinfo[player->readyweapon][player->pclass].atkstate;
        }
    } else {
        newstate = (Statenum)m_game->m_weaponInfo[readyweapon].atkstate;
    }

    setPsprite(ps_weapon, newstate);
    // if (hexen || !(weaponinfo[player->readyweapon].flags & WPF_SILENT))
    //     P_NoiseAlert(player->mo, player->mo); TODO noise

    // heretic_note: does the order matter? can we move it up?
    // if (heretic) { TODO sound
    //     if (player->readyweapon == wp_gauntlets && !player->refire) { // Play the sound for the initial gauntlet attack
    //         S_StartMobjSound(player->mo, heretic_sfx_gntuse);
    //     }
    // }
}

void Player::aimBad(Angle angle, Aim& aim, uint64_t targetMask) {
    aim.m_angle = angle;
    aim.m_zOffset = 0;

    if (m_game->m_freeAim) {
        aim.m_slope = m_game->m_fineTangent[(ANG90 - pitch) >> ANGLETOFINESHIFT];
        aim.m_zOffset = 0;
    } else {
        do {
            aim.m_slope = m_game->m_map.aimLineAttack(this, aim.m_angle, 16 * 64 * FRACUNIT, targetMask);

            if (!m_game->m_map.m_lineTarget) {
                aim.m_angle.m_value += 1 << 26;
                aim.m_slope = m_game->m_map.aimLineAttack(this, aim.m_angle, 16 * 64 * FRACUNIT, targetMask);
            }

            if (!m_game->m_map.m_lineTarget) {
                aim.m_angle.m_value -= 2 << 26;
                aim.m_slope = m_game->m_map.aimLineAttack(this, aim.m_angle, 16 * 64 * FRACUNIT, targetMask);
            }

            if (m_game->isHeretic() && !m_game->m_map.m_lineTarget)
                aim.m_slope = ((lookdir) << FRACBITS) / 173;
        } while (targetMask && (targetMask = 0, !m_game->m_map.m_lineTarget)); // killough 8/2/98
    }
}

void Player::fireSomething(int adder) {
    setPsprite(ps_flash, (Statenum)(m_game->m_weaponInfo[readyweapon].flashstate + adder));

    // killough 3/27/98: prevent recoil in no-clipping mode
    if (!(flags & MF_NOCLIP))
        if (!m_game->hasCompatibility() && m_game->m_weaponRecoil) // phares
            forwardThrust(ANG180 + angle, 2048 * g_recoilValues[readyweapon]);
}

void Player::bulletSlope() {
    Aim aim;
    aimBad(angle, aim, m_game->hasMBFFeatures() ? MF_FRIEND : 0);
    s_bulletSlope = aim.m_slope;
}

void Player::gunShot(bool accurate) {
    int damage = 5 * (m_game->m_rng.random(pr_gunshot) % 3 + 1);
    Angle angle = this->angle;

    if (!accurate) { // killough 5/5/98: remove dependence on order of evaluation:
        int t = m_game->m_rng.random(pr_misfire);
        angle.m_value += (t - m_game->m_rng.random(pr_misfire)) << 18;
    }

    m_game->m_map.lineAttack(this, angle, MISSILERANGE, s_bulletSlope, damage);
}

void Player::weaponReady(Player& player, PspDef& psp) {
    // TODO whatever chicken is
    // if (player.chickenTics) { // Change to the chicken beak
    //     P_ActivateBeak(player);
    //     return;
    // }

    Game* game = player.m_game;

    // get out of attack state
    if (player.state >= &game->m_states[game->m_playerClasses[player.pclass].m_attackState] &&
        player.state <= &game->m_states[game->m_playerClasses[player.pclass].m_attackEndState])
        player.setState((Statenum)game->m_playerClasses[player.pclass].m_normalState);

    if (game->isHeretic()) {
        if (player.readyweapon == wp_staff && psp.state == &game->m_states[HERETIC_S_STAFFREADY2_1] &&
            game->m_rng.random(pr_heretic) < 128) {
            // S_StartMobjSound(player.mo, heretic_sfx_stfcrk); TODO sounds
        }
    } /* else if (game->isHexen()) {
        // hexen does nothing here
    } else if (player.readyweapon == wp_chainsaw && psp.state == &game->m_states[S_SAW]) {
        S_StartMobjSound(player.mo, sfx_sawidl); TODO sounds
    } */

    // check for change
    //  if player is dead, put the weapon away

    if (player.pendingweapon != wp_nochange || !player.health) {
        // change weapon (pending weapon should already be validated)
        Statenum newstate;
        // if (player.powers[pw_weaponlevel2]) TODO heretic / hexen
        //     newstate = wpnlev2info[player.readyweapon].downstate;
        // else if (player.pclass)
        //     newstate = hexen_weaponinfo[player.readyweapon][player.pclass].downstate;
        // else
        newstate = (Statenum)game->m_weaponInfo[player.readyweapon].downstate;
        player.setPsprite(ps_weapon, newstate);
        return;
    }

    // check for fire
    //  the missile launcher and bfg do not auto fire

    if (player.cmd.buttons & BT_ATTACK) {
        if (game->isHexen() || // hexen_note: why is this different?
            !player.attackdown || !(game->m_weaponInfo[player.readyweapon].flags & WPF_NOAUTOFIRE)) {
            player.attackdown = true;
            player.fireWeapon();
            return;
        }
    } else
        player.attackdown = false;

    // bob the weapon based on movement speed
    if (!player.morphTics) {
        int angle = (128 * game->m_playManager.m_levelTime) & FINEMASK;
        psp.sx = FRACUNIT + Fixed::mul(player.m_bob, game->m_fineCosine[angle]);
        angle &= FINEANGLES / 2 - 1;
        psp.sy = WEAPONTOP + Fixed::mul(player.m_bob, game->m_fineSine[angle]);
    }
}

void Player::raise(Player& player, PspDef& psp) {
    Statenum newstate;

    psp.sy -= RAISESPEED;

    if (psp.sy > WEAPONTOP)
        return;

    psp.sy = WEAPONTOP;

    // The weapon has been raised all the way,
    //  so change to the ready state.

    // if (player.powers[pw_weaponlevel2])
    //     newstate = wpnlev2info[player.readyweapon].readystate;
    // else if (player.pclass) {
    //     if (player.pclass == PCLASS_FIGHTER && player.readyweapon == wp_second && player.ammo[MANA_1]) {
    //         newstate = HEXEN_S_FAXEREADY_G;
    //     } else {
    //         newstate = hexen_weaponinfo[player.readyweapon][player.pclass].readystate;
    //     }
    // } else
    newstate = (Statenum)player.m_game->m_weaponInfo[player.readyweapon].readystate;

    player.setPsprite(ps_weapon, newstate);
}

void Player::lower(Player& player, PspDef& psp) {
    if (player.chickenTics || player.morphTics) {
        psp.sy = WEAPONBOTTOM;
    } else {
        psp.sy += LOWERSPEED;
    }

    // Is already down.
    if (psp.sy < WEAPONBOTTOM)
        return;

    // Player is dead.
    if (player.playerstate == PST_DEAD) {
        psp.sy = WEAPONBOTTOM;
        return; // don't bring weapon back up
    }

    // The old weapon has been lowered off the screen,
    // so change the weapon and start raising it

    if (!player.health) { // Player is dead, so keep the weapon off screen.
        player.setPsprite(ps_weapon, player.m_game->m_nullState);
        return;
    }

    if (player.pendingweapon < NUMWEAPONS || !player.m_game->isMBF21()) {
        player.readyweapon = player.pendingweapon;
    }

    player.bringUpWeapon();
}

void Player::doRefire(Player& player, PspDef& psp) {
    // CHECK_WEAPON_CODEPOINTER("A_ReFire", player);

    // check for fire
    //  (if a weaponchange is pending, let it go through instead)

    if ((player.cmd.buttons & BT_ATTACK) && player.pendingweapon == wp_nochange && player.health) {
        player.refire++;
        player.fireWeapon();
    } else {
        player.refire = 0;
        player.checkAmmo();
    }
}

void Player::firePistol(Player& player, PspDef& psp) {
    // CHECK_WEAPON_CODEPOINTER("A_FirePistol", player);

    // S_StartMobjSound(player->mo, sfx_pistol); TODO sound

    player.setState(S_PLAY_ATK2);
    player.subtractAmmo(1);

    player.fireSomething(0); // phares
    player.bulletSlope();
    player.gunShot(!player.refire);
}

void Player::fireShotgun(Player& player, PspDef& psp) {
    //   CHECK_WEAPON_CODEPOINTER("A_FireShotgun", player);

    //   S_StartMobjSound(player->mo, sfx_shotgn); TODO sound
    player.setState(S_PLAY_ATK2);

    player.subtractAmmo(1);
    player.fireSomething(0); // phares
    player.bulletSlope();
    for (size_t i = 0; i < 7; i++)
        player.gunShot(false);
}

void Player::fireShotgun2(Player& player, PspDef& psp) {
    // CHECK_WEAPON_CODEPOINTER("A_FireShotgun2", player);

    // S_StartMobjSound(player->mo, sfx_dshtgn); TODO sound
    player.setState(S_PLAY_ATK2);
    player.subtractAmmo(2);
    player.fireSomething(0); // phares
    player.bulletSlope();

    for (size_t i = 0; i < 20; i++) {
        auto& rng = player.m_game->m_rng;
        int damage = 5 * (rng.random(pr_shotgun) % 3 + 1);
        Angle angle = player.angle;
        // killough 5/5/98: remove dependence on order of evaluation:
        int t = rng.random(pr_shotgun);
        angle.m_value += (t - rng.random(pr_shotgun)) << 19;
        t = rng.random(pr_shotgun);
        player.m_game->m_map.lineAttack(
            &player, angle, MISSILERANGE, s_bulletSlope + ((t - rng.random(pr_shotgun)) << 5), damage);
    }
}

void Player::fireCGun(Player& player, PspDef& psp) {
    bool has_ammo;

    //   CHECK_WEAPON_CODEPOINTER("A_FireCGun", player);

    has_ammo = player.ammo[player.m_game->m_weaponInfo[player.readyweapon].ammo] || player.cheats & CF_INFINITE_AMMO;

    //   if (has_ammo || comp[comp_sound]) TODO comp
    //     S_StartMobjSound(player.mo, sfx_pistol); TODO sound

    if (!has_ammo)
        return;

    player.setState(S_PLAY_ATK2);
    player.subtractAmmo(1);

    player.fireSomething(psp.state - &player.m_game->m_states[S_CHAIN1]); // phares

    player.bulletSlope();

    player.gunShot(!player.refire);
}

}