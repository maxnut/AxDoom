#include "player.hpp"
#include "cast.hpp"
#include "doom/angle.hpp"
#include "doom/defs.hpp"
#include "doom/event.hpp"
#include "doom/game.hpp"
#include "doom/math.hpp"
#include "doom/play/map.hpp"
#include "doom/sounds.hpp"
#include "app.hpp"
#include "doom/strings.hpp"
#include "settings.hpp"
#include "sounds.hpp"
#include "utils.hpp"
#include "wad_manager.hpp"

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

    if (pendingweapon == getGame()->m_wpChainsaw) mo->startSound(getGame()->m_sfxSawup);

    if (pendingweapon >= NUMWEAPONS) spdlog::warn("Player::bringUpWeapon: weaponinfo overrun has occurred.");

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
    newstate = (Statenum)getGame()->m_weaponInfo[pendingweapon].upstate;
    // }

    assert(pendingweapon != wp_nochange);

    pendingweapon = wp_nochange;
    // killough 12/98: prevent pistol from starting visibly at bottom of screen:
    psprites[ps_weapon].sy = getGame()->hasMBFFeatures() ? WEAPONBOTTOM + FRACUNIT * 2 : WEAPONBOTTOM;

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
    newstate = (Statenum)getGame()->m_weaponInfo[readyweapon].downstate;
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

        State* state = &getGame()->m_states[stnum];
        psp.state = state;
        psp.tics = state->m_tics; // could be 0

        if (getGame()->isHexen()) {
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
            if (!psp.state) break;
        }
        stnum = psp.state->m_nextState;
    } while (!psp.tics); // an initial state of 0 could cycle through
}

void Player::setInitialInventory(Game* game) {
    if (game->isHexen()) {
        readyweapon = pendingweapon = wp_first;
        weaponowned[wp_first] = true;
    } else {
        readyweapon = pendingweapon = game->m_wpPistol;
        weaponowned[game->m_wpFist] = true;
        weaponowned[game->m_wpPistol] = true;
        if (game->isHeretic())
            ammo[am_goldwand] = 50;
        else
            ammo[am_clip] = game->m_initialBullets;
    }

    for (size_t i = 0; i < NUMAMMO; i++) maxammo[i] = game->m_maxAmmo[i];
}

void Player::kill(Mobj* source, Mobj* target) {
    if (!source) {
        frags[getGame()->getPlayerID(this)]++;
    }

    target->flags &= ~MF_SOLID;
    target->flags2 &= ~MF2_FLY;
    powers[pw_flight] = 0;
    powers[pw_weaponlevel2] = 0;
    playerstate = PST_DEAD;
    dropWeapon();
    if (target->flags2 & MF2_FIREDAMAGE) { // Player flame death
        switch (pclass) {
        case PCLASS_NULL: // heretic
            target->setState(HERETIC_S_PLAY_FDTH1);
            return;
        case PCLASS_FIGHTER:
            // S_StartMobjSound(target, hexen_sfx_player_fighter_burn_death);
            target->setState(HEXEN_S_PLAY_F_FDTH1);
            return;
        case PCLASS_CLERIC:
            // S_StartMobjSound(target, hexen_sfx_player_cleric_burn_death);
            target->setState(HEXEN_S_PLAY_C_FDTH1);
            return;
        case PCLASS_MAGE:
            // S_StartMobjSound(target, hexen_sfx_player_mage_burn_death);
            target->setState(HEXEN_S_PLAY_M_FDTH1);
            return;
        default:
            break;
        }
    }
    if (target->flags2 & MF2_ICEDAMAGE) {
        // Player ice death
        target->flags &= ~(7 << MF_TRANSSHIFT); //no translation
        target->flags |= MF_ICECORPSE;
        switch (pclass) {
        case PCLASS_FIGHTER:
            target->setState(HEXEN_S_FPLAY_ICE);
            return;
        case PCLASS_CLERIC:
            target->setState(HEXEN_S_CPLAY_ICE);
            return;
        case PCLASS_MAGE:
            target->setState(HEXEN_S_MPLAY_ICE);
            return;
        case PCLASS_PIG:
            target->setState(HEXEN_S_PIG_ICE);
            return;
        default:
            break;
        }
    }

    // if (target->player == &players[consoleplayer] && automap_active)
    //   AM_Stop(true);    // don't die in auto map; switch view prior to dying
}

bool Player::dealDamage(Mobj* target, Mobj* inflictor, Mobj* source, int& damage) {
    // end of game hell hack
    if (!getGame()->isRaven() && target->subsector->sector->special == 11 && damage >= target->health) {
        damage = target->health - 1;
    }

    // Below certain threshold,
    // ignore damage in GOD mode, or with INVUL power.
    // killough 3/26/98: make god mode 100% god mode in non-compat mode

    if (!getGame()->isHexen() && (damage < 1000 || (!getGame()->m_comp[comp_god] && (cheats & CF_GODMODE))) &&
        (cheats & CF_GODMODE || powers[pw_invulnerability])) {
        return false;
    }

    if (getGame()->isHexen()) {
        int i;
        int saved;
        Fixed savedPercent = getGame()->m_playerClasses[pclass].m_autoArmorSave + armorpoints[ARMOR_ARMOR] +
            armorpoints[ARMOR_SHIELD] + armorpoints[ARMOR_HELMET] + armorpoints[ARMOR_AMULET];
        if (savedPercent) { // armor absorbed some damage
            if (savedPercent > 100 * FRACUNIT) {
                savedPercent = 100 * FRACUNIT;
            }
            for (i = 0; i < NUMARMOR; i++) {
                if (armorpoints[i]) {
                    armorpoints[i] -= Fixed::div(
                        Fixed::mul(damage << FRACBITS, getGame()->m_playerClasses[pclass].m_armorIncrement[i]),
                        300 * FRACUNIT);
                    if (armorpoints[i] < 2 * FRACUNIT) {
                        armorpoints[i] = 0;
                    }
                }
            }
            saved = Fixed::div(Fixed::mul(damage << FRACBITS, savedPercent), 100 * FRACUNIT);
            if (saved > savedPercent * 2) {
                saved = savedPercent * 2;
            }
            damage -= saved >> FRACBITS;
        }
    } else {
        if (armortype) {
            int saved;

            if (getGame()->isHeretic()) {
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
    }

    // if (
    //   raven &&
    //   damage >= health &&
    //   (skill_info.flags & SI_AUTO_USE_HEALTH || deathmatch) &&
    //   !chickenTics && !morphTics
    // )
    // {                       // Try to use some inventory health
    //   P_AutoUseHealth(player, damage - health + 1);
    // }

    playerHealth -= damage; // mirror mobj health here for Dave
    if (playerHealth < 0) playerHealth = 0;

    attacker = Mobj::ref(source);
    damagecount += damage; // add damage after armor / invuln

    if (damagecount > 100) damagecount = 100; // teleport stomp does 10k points...

    // if (raven && player == &players[consoleplayer])
    // {
    //   SB_PaletteFlash(false);
    // }
    return true;
}

void Player::bob(Angle angle, Fixed move) {
    if (!getGame()->hasMBFFeatures() && !getGame()->m_prboomComp[PC_PRBOOM_FRICTION].state) return;
    playerMomx += Fixed::mul(move, getGame()->m_fineCosine[angle.m_value >>= ANGLETOFINESHIFT]);
    playerMomy += Fixed::mul(move, getGame()->m_fineSine[angle]);
}

void Player::forwardThrust(Angle angle, Fixed move) {
    Mobj* mo = this->mo.get();
    angle.m_value >>= ANGLETOFINESHIFT;

    if ((mo->flags & MF_FLY) && mo->pitch != 0) {
        Angle pit = mo->pitch >> ANGLETOFINESHIFT;
        Fixed zpush = Fixed::mul(move, getGame()->m_fineSine[pit]);
        mo->momz -= zpush;
        move = Fixed::mul(move, getGame()->m_fineCosine[pit]);
    }
    getGame()->m_mapFormat->playerThrust(this, angle, move);
}

void Player::thrust(Angle angle, Fixed move) {
    angle.m_value >>= ANGLETOFINESHIFT;
    getGame()->m_mapFormat->playerThrust(this, angle, move);
}

void Player::handleExCmdLook() {
    Mobj* mo = this->mo.get();
    int look = cmd.ex.look;
    if (look) {
        if (look == XC_LOOK_RESET) {
            mo->pitch = 0;
        } else {
            mo->pitch.m_value += look << 16;
            getGame()->checkPitch((signed int*)&mo->pitch.m_value);
        }
    }
}

Angle Player::getPitch() const {
    return settings::get("game.freeaim", false) ? Angle(mo->pitch) : Angle(-(Angle)(lookdir * ANG1 / M_PI));
}

void Player::move() {
    Mobj* mo = this->mo.get();

    // handleExCmdLook();
    int look = cmd.ex.look;
    if (look) {
        if (look == XC_LOOK_RESET) {
            mo->pitch = 0;
        } else {
            mo->pitch.m_value += look << 16;
            getGame()->checkPitch((signed int*)&mo->pitch.m_value);
        }
    }

    // if (getGame()->isRaven()) return Raven_P_MovePlayer(player);

    mo->angle.m_value += cmd.angleturn << 16;

    // if (demo_smoothturns && player == &players[displayplayer]) {
    //     R_SmoothPlaying_Add(cmd->angleturn << 16);
    // }

    m_onGround = (mo->z <= mo->floorz || mo->flags2 & MF2_ONMOBJ);

    if ((mo->flags & MF_FLY) && this == &getGame()->m_players[getGame()->m_consolePlayer] && getGame()->m_upmove != 0) {
        mo->momz = getGame()->m_upmove << 8;
    }

    // killough 10/98:
    //
    // We must apply thrust to the player and bobbing separately, to avoid
    // anomalies. The thrust applied to bobbing is always the same strength on
    // ice, because the player still "works just as hard" to move, while the
    // thrust applied to the movement varies with 'movefactor'.

    //e6y
    if ((!getGame()->hasDemoCompatibility() && !getGame()->hasMBFFeatures() &&
         !getGame()->m_prboomComp[PC_PRBOOM_FRICTION].state) ||
        (cmd.forwardmove | cmd.sidemove)) // killough 10/98
    {
        if (m_onGround || mo->flags & MF_BOUNCES || (mo->flags & MF_FLY)) // killough 8/9/98
        {
            int friction = 0;
            int movefactor = getGame()->m_map.getMoveFactor(mo, &friction);

            // killough 11/98:
            // On sludge, make bobbing depend on efficiency.
            // On ice, make it depend on effort.

            int bobfactor = friction < ORIG_FRICTION ? movefactor : ORIG_FRICTION_FACTOR;

            if (getGame()->m_mapFormat->zdoom && !movefactor) bobfactor = movefactor;

            if (cmd.forwardmove) {
                bob(mo->angle, cmd.forwardmove * bobfactor);
                forwardThrust(mo->angle, cmd.forwardmove * movefactor);
            }

            if (cmd.sidemove) {
                bob(mo->angle - ANG90, cmd.sidemove * bobfactor);
                thrust(mo->angle - ANG90, cmd.sidemove * movefactor);
            }
        } else if (getGame()->m_mapInfoManager.air_control) {
            int friction, movefactor = getGame()->m_map.getMoveFactor(mo, &friction);

            movefactor = Fixed::mul(movefactor, getGame()->m_mapInfoManager.air_control);

            if (cmd.forwardmove) {
                bob(mo->angle, cmd.forwardmove * movefactor);
                thrust(mo->angle, cmd.forwardmove * movefactor);
            }

            if (cmd.sidemove) {
                bob(mo->angle - ANG90, cmd.sidemove * movefactor);
                thrust(mo->angle - ANG90, cmd.sidemove * movefactor);
            }
        }
        if (mo->state == &getGame()->m_states[S_PLAY]) mo->setState(S_PLAY_RUN1);
    }
}

void Player::calcHeight() {
    Mobj* mo = this->mo.get();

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

    if ((mo->flags & MF_FLY) && !m_onGround) {
        m_bob = FRACUNIT / 2;
    }

    if (getGame()->hasMBFFeatures()) {
        if (getGame()->m_playerBobbing) {
            m_bob = (Fixed::mul(playerMomx, playerMomx) + Fixed::mul(playerMomy, playerMomy)) >> 2;
        }
    } else {
        if (getGame()->hasDemoCompatibility() || getGame()->m_playerBobbing ||
            getGame()->m_prboomComp[PC_FORCE_INCORRECT_BOBBING_IN_BOOM].state) {
            m_bob = (Fixed::mul(mo->momx, mo->momx) + Fixed::mul(mo->momy, mo->momy)) >> 2;
        }
    }

    //e6y
    if (/*!getGame()->m_prboomComp[PC_PRBOOM_FRICTION].state && */ getGame()->m_compLevel >= boom_202_compatibility &&
        getGame()->m_compLevel <= lxdoom_1_compatibility && mo->friction > ORIG_FRICTION) // ice?
    {
        if (m_bob > (MAXBOB >> 2)) m_bob = MAXBOB >> 2;
    } else {
        if (m_bob > MAXBOB) m_bob = MAXBOB;
    }

    if (mo->flags2 & MF2_FLY && !m_onGround) {
        m_bob = FRACUNIT / 2;
    }

    if (!m_onGround && !getGame()->isRaven()) {
        viewz = mo->z + getGame()->m_viewHeight;

        if (viewz > mo->ceilingz - 4 * FRACUNIT) viewz = mo->ceilingz - 4 * FRACUNIT;

        return;
    }

    int angle = (FINEANGLES / 20 * getGame()->m_playManager.m_levelTime) & FINEMASK;
    // Fixed bob = m_bob * dsda_ViewBob() / 4;
    Fixed bob = m_bob * 3.0 / 4;
    bob = Fixed::mul(bob / 2, getGame()->m_fineSine[angle]);

    // move viewheight

    if (playerstate == PST_LIVE) {
        viewheight += deltaviewheight;

        if (viewheight > getGame()->m_viewHeight) {
            viewheight = getGame()->m_viewHeight;
            deltaviewheight = 0;
        }

        if (viewheight < getGame()->m_viewHeight / 2) {
            viewheight = getGame()->m_viewHeight / 2;
            if (deltaviewheight <= 0) deltaviewheight = 1;
        }

        if (deltaviewheight) {
            deltaviewheight += FRACUNIT / 4;
            if (!deltaviewheight) deltaviewheight = 1;
        }
    }

    if (chickenTics || morphTics) {
        viewz = mo->z + viewheight - (20 * FRACUNIT);
    } else {
        viewz = mo->z + viewheight + bob;
    }

    if (playerstate != PST_DEAD && mo->z <= mo->floorz) {
        if (mo->floorclip)
            viewz -= mo->floorclip;
        else if (mo->flags2 & MF2_FEETARECLIPPED)
            viewz -= FOOTCLIPSIZE;
    }

    if (viewz > mo->ceilingz - 4 * FRACUNIT) viewz = mo->ceilingz - 4 * FRACUNIT;

    if (getGame()->isHeretic() && viewz < mo->floorz + 4 * FRACUNIT) viewz = mo->floorz + 4 * FRACUNIT;
}

void Player::inSpecialSector() {
    Sector* sector = mo->subsector->sector;
    if (mo->z != sector->floorheight) return;
    getGame()->m_mapFormat->playerInSpecialSector(this, sector);
}

void Player::onSpecialFlat(int floorType) {
    Mobj* mo = this->mo.get();

    if (mo->z != mo->floorz) return;
    switch (floorType) {
    default:
        break;
    case FLOOR_LAVA: {
        if (!(getGame()->m_playManager.m_levelTime & 31)) {
            mo->dealDamage(nullptr, nullptr, 10);
            mo->startSound(hexen_sfx_lava_sizzle);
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

    Mobj* mo = this->mo.get();

    if (getGame()->m_movementSmooth) {
        prev_viewz = viewz;
        // prev_viewangle = R_SmoothPlaying_Get(player); TODO smooth playing
        prev_viewangle = mo->angle;
        prev_viewpitch = getPitch();

        if (&getGame()->m_players[getGame()->m_displayPlayer] == this) {
            getGame()->resetWalkcam();
        }
    }

    // killough 2/8/98, 3/21/98:
    if (cheats & CF_NOCLIP)
        mo->flags |= MF_NOCLIP;
    else
        mo->flags &= ~MF_NOCLIP;

    // chain saw run forward

    if (mo->flags & MF_JUSTATTACKED) {
        cmd.angleturn = 0;
        cmd.forwardmove = 0xc800 / 512;
        cmd.sidemove = 0;
        mo->flags &= ~MF_JUSTATTACKED;
    }

    if (getGame()->isHexen()) worldTimer++;

    if (playerstate == PST_DEAD) {
        deathThink();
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

    if (mo->reactiontime)
        mo->reactiontime--;
    else {
        move();

        if (getGame()->isHexen()) {
            if (powers[pw_speed] && !(getGame()->m_playManager.m_levelTime & 1) &&
                approxDistance(mo->momx, mo->momy) > 12 * FRACUNIT) {
                auto speedMo = getGame()->m_playManager.spawnMobj(mo->x, mo->y, mo->z, HEXEN_MT_PLAYER_SPEED);
                if (speedMo) {
                    speedMo->angle = mo->angle;
                    int playerNum = getGame()->getPlayerID(this);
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
                    speedMo->target = this->mo;
                    speedMo->special1.i = pclass;
                    if (speedMo->special1.i > 2) {
                        speedMo->special1.i = 0;
                    }
                    speedMo->spritenum = mo->spritenum;
                    speedMo->floorclip = mo->floorclip;
                    if (this == &getGame()->m_players[getGame()->m_consolePlayer]) {
                        speedMo->flags2 |= MF2_DONTDRAW;
                    }
                }
            }
        }
    }

    calcHeight(); // Determines view height and bobbing

    // Determine if there's anything about the sector you're in that's
    // going to affect you, like painful floors.

    if (mo->subsector->sector->isSpecialSector()) inSpecialSector();

    if (getGame()->isHexen()) {
        if ((floorType = mo->getFloorType()) != FLOOR_SOLID) {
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
                    mo->momz = 6 * FRACUNIT;
                } else {
                    mo->momz = 9 * FRACUNIT;
                }
                mo->flags2 &= ~MF2_ONMOBJ;
                jumpTics = 18;
            } else if (cmd.arti & AFLAG_SUICIDE) {
                mo->dealDamage(nullptr, nullptr, 10000);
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
            mo->momz = getGame()->m_jump * FRACUNIT;
            mo->flags2 &= ~MF2_ONMOBJ;
            jumpTics = 18;
        }
    }

    if (getGame()->isRaven() && cmd.buttons & BT_SPECIAL) {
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

        if (getGame()->hasDemoCompatibility()) { // compatibility mode -- required for old demos -- killough
            //e6y
            if (!getGame()->m_prboomComp[PC_ALLOW_SSG_DIRECT].state)
                newweapon = WeaponType((cmd.buttons & BT_WEAPONMASK_OLD) >> BT_WEAPONSHIFT);

            if (!getGame()->isHexen()) {
                if (newweapon == getGame()->m_wpFist && weaponowned[getGame()->m_wpChainsaw] &&
                    (readyweapon != getGame()->m_wpChainsaw || (!getGame()->isHeretic() && !powers[pw_strength])))
                    newweapon = getGame()->m_wpChainsaw;

                if (!getGame()->isHeretic() && WadManager::get()->getGameMode() == commercial &&
                    newweapon == wp_shotgun && weaponowned[wp_supershotgun] && readyweapon != wp_supershotgun)
                    newweapon = wp_supershotgun;
            }
        }

        // killough 2/8/98, 3/22/98 -- end of weapon selection changes

        if (weaponowned[newweapon] && newweapon != readyweapon)

            // Do not go to plasma or BFG in shareware,
            //  even if cheated.

            // heretic_note: ignoring this...not sure it's worth worrying about
            if ((newweapon != wp_plasma && newweapon != wp_bfg) || (WadManager::get()->getGameMode() != shareware))
                pendingweapon = newweapon;
    }

    // check for use

    if (cmd.buttons & BT_USE) {
        if (!usedown) {
            getGame()->m_map.useLines(this);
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

    if (powers[pw_strength]) powers[pw_strength]++;

    // killough 1/98: Make idbeholdx toggle:

    if (powers[pw_invulnerability] > 0) // killough
    {
        if (pclass == PCLASS_CLERIC) {
            if (!(getGame()->m_playManager.m_levelTime & 7) && mo->flags & MF_SHADOW && !(mo->flags2 & MF2_DONTDRAW)) {
                mo->flags &= ~MF_SHADOW;
                if (!(mo->flags & MF_ALTSHADOW)) {
                    mo->flags2 |= MF2_DONTDRAW | MF2_NONSHOOTABLE;
                }
            }
            if (!(getGame()->m_playManager.m_levelTime & 31)) {
                if (mo->flags2 & MF2_DONTDRAW) {
                    if (!(mo->flags & MF_SHADOW)) {
                        mo->flags |= MF_SHADOW | MF_ALTSHADOW;
                    } else {
                        mo->flags2 &= ~(MF2_DONTDRAW | MF2_NONSHOOTABLE);
                    }
                } else {
                    mo->flags |= MF_SHADOW;
                    mo->flags &= ~MF_ALTSHADOW;
                }
            }
        }

        if (!(--powers[pw_invulnerability])) {
            mo->flags2 &= ~(MF2_INVULNERABLE | MF2_REFLECTIVE);
            if (pclass == PCLASS_CLERIC) {
                mo->flags2 &= ~(MF2_DONTDRAW | MF2_NONSHOOTABLE);
                mo->flags &= ~(MF_SHADOW | MF_ALTSHADOW);
            }
        }
    }

    if (powers[pw_minotaur]) powers[pw_minotaur]--;

    if (powers[pw_speed]) powers[pw_speed]--;

    if (powers[pw_invisibility] > 0) // killough
        if (!--powers[pw_invisibility]) mo->flags &= ~MF_SHADOW;

    if (powers[pw_infrared] > 0) // killough
        powers[pw_infrared]--;

    if (powers[pw_ironfeet] > 0) // killough
        powers[pw_ironfeet]--;

    if (powers[pw_flight] && (!getGame()->isHexen() || getGame()->m_netGame)) {
        if (!--powers[pw_flight]) {
            // P_PlayerEndFlight(player);
        }
    }

    if (powers[pw_weaponlevel2]) {
        if (!--powers[pw_weaponlevel2]) {
            if ((readyweapon == wp_phoenixrod) &&
                (psprites[ps_weapon].state != &getGame()->m_states[HERETIC_S_PHOENIXREADY]) &&
                (psprites[ps_weapon].state != &getGame()->m_states[HERETIC_S_PHOENIXUP])) {
                setPsprite(ps_weapon, HERETIC_S_PHOENIXREADY);
                ammo[am_phoenixrod] -= USE_PHRD_AMMO_2;
                refire = 0;
            } else if ((readyweapon == wp_gauntlets) || (readyweapon == wp_staff)) {
                pendingweapon = readyweapon;
            }
        }
    }

    if (damagecount) damagecount--;

    if (bonuscount) bonuscount--;

    if (hazardcount) {
        hazardcount--;
        if (!(getGame()->m_playManager.m_levelTime % hazardinterval) && hazardcount > 16 * TICRATE)
            mo->dealDamage(nullptr, nullptr, 5);
    }

    if (poisoncount && !(getGame()->m_playManager.m_levelTime & 15)) {
        poisoncount -= 5;
        if (poisoncount < 0) {
            poisoncount = 0;
        }
        // P_PoisonDamage(player, poisoner, 1, true);
    }

    // Handling colormaps.
    // killough 3/20/98: reformat to terse C syntax
    if (!getGame()->isRaven())
        fixedcolormap =
            /*dsda_PowerPalette() && */ (powers[pw_invulnerability] > 4 * 32 || powers[pw_invulnerability] & 8)
            ? INVERSECOLORMAP
            : powers[pw_infrared] > 4 * 32 || powers[pw_infrared] & 8;
    else {
        if (!getGame()->isHexen() && powers[pw_invulnerability]) {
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
            } else if (!(getGame()->m_playManager.m_levelTime & 16) &&
                       this == &getGame()->m_players[getGame()->m_consolePlayer]) {
                if (getGame()->m_newTorch) {
                    if (fixedcolormap + getGame()->m_newTorchDelta > 7 ||
                        fixedcolormap + getGame()->m_newTorchDelta < 1 || getGame()->m_newTorch == fixedcolormap) {
                        getGame()->m_newTorch = 0;
                    } else {
                        fixedcolormap += getGame()->m_newTorchDelta;
                    }
                } else {
                    getGame()->m_newTorch = (getGame()->m_rng.mrandom() & 7) + 1;
                    getGame()->m_newTorchDelta = (getGame()->m_newTorch == fixedcolormap)
                        ? 0
                        : ((getGame()->m_newTorch > fixedcolormap) ? 1 : -1);
                }
            }
        } else {
            fixedcolormap = 0;
        }
    }
}

void Player::deathThink() {
    constexpr unsigned int ANG5 = ANG90 / 18;

    Angle angle;
    Angle delta;

    Mobj* mo = this->mo.get();

    movePsprites();

    bool freeAim = settings::get("game.freeaim", false);

    // fall to the ground

    m_onGround = (mo->z <= mo->floorz);
    if (mo->type == getGame()->m_mtSkullPop || (getGame()->isHexen() && mo->type == HEXEN_MT_ICECHUNK)) {
        // Flying bloody skull
        this->viewheight = 6 * FRACUNIT;
        this->deltaviewheight = 0;
        if (m_onGround) {
            if (getGame()->isRaven() && !freeAim) {
                if (this->lookdir < 60) {
                    int lookDelta;

                    lookDelta = (60 - this->lookdir) / 8;
                    if (lookDelta < 1 && (getGame()->m_playManager.m_levelTime & 1)) {
                        lookDelta = 1;
                    } else if (lookDelta > 6) {
                        lookDelta = 6;
                    }
                    this->lookdir += lookDelta;
                }
            } else if ((int)mo->pitch > -(int)ANG1 * 19) {
                mo->pitch.m_value -= ((int)ANG1 * 19 - mo->pitch) / 8;
            }
        }
    } else if (!(mo->flags2 & MF2_ICEDAMAGE)) {
        if (this->viewheight > 6 * FRACUNIT) this->viewheight -= FRACUNIT;

        if (this->viewheight < 6 * FRACUNIT) this->viewheight = 6 * FRACUNIT;

        this->deltaviewheight = 0;

        if (freeAim) {
            const int delta = (Angle)-Fixed::div(-6 * ANG1, FIXED_PI);

            if ((int)mo->pitch > 0) {
                mo->pitch.m_value -= delta;
            } else if ((int)mo->pitch < 0) {
                mo->pitch.m_value += delta;
            }

            if (abs((int)mo->pitch) < delta) {
                mo->pitch = 0;
            }
        } else {
            if (this->lookdir > 0) {
                this->lookdir -= 6;
            } else if (this->lookdir < 0) {
                this->lookdir += 6;
            }
            if (abs(this->lookdir) < 6) {
                this->lookdir = 0;
            }
        }
    }

    calcHeight();

    if (this->attacker && this->attacker.get() != mo) {
        if (getGame()->isHexen()) {
            int dir = mo->faceMobj(this->attacker.get(), &delta);
            if (delta < ANG1 * 10) { // Looking at killer, so fade damage and poison counters
                if (this->damagecount) {
                    this->damagecount--;
                }
                if (this->poisoncount) {
                    this->poisoncount--;
                }
            }
            delta = delta / 8;
            if (delta > ANG1 * 5) {
                delta = ANG1 * 5;
            }
            if (dir) { // Turn clockwise
                mo->angle.m_value += delta;
            } else { // Turn counter clockwise
                mo->angle.m_value -= delta;
            }
        } else {
            angle = getGame()->pointToAngle2(mo->x, mo->y, this->attacker->x, this->attacker->y);

            delta = angle - mo->angle;

            if (delta < ANG5 || delta > (unsigned)-ANG5) {
                // Looking at killer,
                //  so fade damage flash down.

                mo->angle = angle;

                if (this->damagecount) this->damagecount--;
            } else if (delta < ANG180)
                mo->angle.m_value += ANG5;
            else
                mo->angle.m_value -= ANG5;
        }
    } else if (this->damagecount || this->poisoncount) {
        if (this->damagecount)
            this->damagecount--;
        else
            this->poisoncount--;
    }

    if (this->cmd.buttons & BT_USE) {
        // dsda_DeathUse(player);
        getGame()->loadMap(getGame()->m_map.m_episode, getGame()->m_map.m_mapNum, false, true);
    }

    // R_SmoothPlaying_Reset(player); // e6y TODO smooth playing
}

bool Player::checkAmmo() {
    AmmoType ammo;
    int count; // Regular

    // if (getGame()->isHeretic()) TODO heretic
    //     return Heretic_P_CheckAmmo(player);
    // if (getGame()->isHexen()) TODO hexen
    //     return P_CheckMana(player);

    ammo = getGame()->m_weaponInfo[readyweapon].ammo;
    if (getGame()->isMBF21())
        count = getGame()->m_weaponInfo[readyweapon].ammopershot;
    else if (readyweapon == wp_bfg) // Minimal amount for one shot varies.
        count = getGame()->m_bfgCells;
    else if (readyweapon == wp_supershotgun) // Double barrel.
        count = 2;
    else
        count = 1;

    // Some do not need ammunition anyway.
    // Return if current ammunition sufficient.

    if (cheats & CF_INFINITE_AMMO || ammo == am_noammo || this->ammo[ammo] >= count) return true;

    // Out of ammo, pick a weapon to change to.
    //
    // killough 3/22/98: for old demos we do the switch here and now;
    // for Boom games we cannot do this, and have different player
    // preferences across demos or networks, so we have to use the
    // G_BuildTiccmd() interface instead of making the switch here.

    if (getGame()->hasDemoCompatibility()) {
        pendingweapon = switchWeapon(); // phares TODO switchWeapon
        // Now set appropriate weapon overlay.
        setPsprite(ps_weapon, (Statenum)getGame()->m_weaponInfo[readyweapon].downstate);
    }

    return false;
}

void Player::subtractAmmo(int vanillaAmount) {
    int amount;
    AmmoType ammotype = getGame()->m_weaponInfo[readyweapon].ammo;

    if (cheats & CF_INFINITE_AMMO || (getGame()->isMBF21() && ammotype == am_noammo))
        return; // [XA] hmm... I guess vanilla/boom will go out of bounds then?

    if (getGame()->isMBF21() && (getGame()->m_weaponInfo[readyweapon].intflags & WIF_ENABLEAPS))
        amount = getGame()->m_weaponInfo[readyweapon].ammopershot;
    else
        amount = vanillaAmount;

    ammo[ammotype] -= amount;

    if (getGame()->isMBF21() && ammo[ammotype] < 0) ammo[ammotype] = 0;
}

void Player::fireWeapon() {
    Statenum newstate;

    if (!checkAmmo()) return;

    // dsda_WatchWeaponFire(player->readyweapon);

    mo->setState((Statenum)getGame()->m_playerClasses[pclass].m_fireWeaponState);

    if (getGame()->isHeretic()) {
        WeaponInfo* wpinfo;

        wpinfo = /* powers[pw_weaponlevel2] ? &wpnlev2info[0] : TODO wpnlev2 */ &getGame()->m_weaponInfo[0];
        newstate = (Statenum)(refire ? wpinfo[readyweapon].holdatkstate : wpinfo[readyweapon].atkstate);
    } else if (getGame()->isHexen()) {
        if (pclass == PCLASS_FIGHTER && readyweapon == wp_second && ammo[MANA_1] > 0) { // Glowing axe
            newstate = HEXEN_S_FAXEATK_G1;
        } else {
            // TODO hexen
            // newstate = refire ? hexen_weaponinfo[player->readyweapon][player->pclass].holdatkstate
            //                           : hexen_weaponinfo[player->readyweapon][player->pclass].atkstate;
        }
    } else {
        newstate = (Statenum)getGame()->m_weaponInfo[readyweapon].atkstate;
    }

    setPsprite(ps_weapon, newstate);
    if (getGame()->isHexen() || !(getGame()->m_weaponInfo[readyweapon].flags & WPF_SILENT))
        getGame()->m_map.noiseAlert(mo.get(), mo.get());

    // heretic_note: does the order matter? can we move it up?
    // if (heretic) { TODO sound
    //     if (player->readyweapon == wp_gauntlets && !player->refire) { // Play the sound for the initial gauntlet attack
    //         S_StartMobjSound(player->mo, heretic_sfx_gntuse);
    //     }
    // }
}

void Player::doAim(Angle angle, Aim& aim, uint64_t targetMask) {
    auto& map = getGame()->m_map;

    aim.m_angle = angle;

    if (settings::get("game.freeaim", false)) {
        aim.m_slope = getGame()->m_fineTangent[(ANG90 - mo->pitch) >> ANGLETOFINESHIFT];
        aim.m_zOffset = 0;
    } else {
        do {
            aim.m_slope = map.aimLineAttack(mo.get(), aim.m_angle, 16 * 64 * FRACUNIT, targetMask);

            if (!map.m_lineTarget) {
                aim.m_angle.m_value += 1 << 26;
                aim.m_slope = map.aimLineAttack(mo.get(), aim.m_angle, 16 * 64 * FRACUNIT, targetMask);
            }

            if (!map.m_lineTarget) {
                aim.m_angle.m_value -= 2 << 26;
                aim.m_slope = map.aimLineAttack(mo.get(), aim.m_angle, 16 * 64 * FRACUNIT, targetMask);
            }

            if (!map.m_lineTarget) {
                aim.m_angle.m_value = angle;
                aim.m_slope = getGame()->isRaven() ? ((lookdir) << FRACBITS) / 173 : 0;
            }
        } while (targetMask && (targetMask = 0, !map.m_lineTarget)); // killough 8/2/98

        aim.m_zOffset = getGame()->isRaven() ? ((lookdir) << FRACBITS) / 173 : 0;
    }
}

void Player::doAimBad(Angle angle, Aim& aim, uint64_t targetMask) {
    aim.m_angle = angle;
    aim.m_zOffset = 0;

    if (settings::get("game.freeaim", false)) {
        aim.m_slope = getGame()->m_fineTangent[(ANG90 - mo->pitch) >> ANGLETOFINESHIFT];
        aim.m_zOffset = 0;
    } else {
        do {
            aim.m_slope = getGame()->m_map.aimLineAttack(mo.get(), aim.m_angle, 16 * 64 * FRACUNIT, targetMask);

            if (!getGame()->m_map.m_lineTarget) {
                aim.m_angle.m_value += 1 << 26;
                aim.m_slope = getGame()->m_map.aimLineAttack(mo.get(), aim.m_angle, 16 * 64 * FRACUNIT, targetMask);
            }

            if (!getGame()->m_map.m_lineTarget) {
                aim.m_angle.m_value -= 2 << 26;
                aim.m_slope = getGame()->m_map.aimLineAttack(mo.get(), aim.m_angle, 16 * 64 * FRACUNIT, targetMask);
            }

            if (getGame()->isHeretic() && !getGame()->m_map.m_lineTarget) aim.m_slope = ((lookdir) << FRACBITS) / 173;
        } while (targetMask && (targetMask = 0, !getGame()->m_map.m_lineTarget)); // killough 8/2/98
    }
}

void Player::fireSomething(int adder) {
    setPsprite(ps_flash, (Statenum)(getGame()->m_weaponInfo[readyweapon].flashstate + adder));

    // killough 3/27/98: prevent recoil in no-clipping mode
    if (!(mo->flags & MF_NOCLIP))
        if (!getGame()->hasCompatibility() && getGame()->m_weaponRecoil) // phares
            forwardThrust(ANG180 + mo->angle, 2048 * g_recoilValues[readyweapon]);
}

void Player::bulletSlope() {
    Aim aim;
    doAimBad(mo->angle, aim, getGame()->hasMBFFeatures() ? MF_FRIEND : 0);
    getGame()->m_bulletSlope = aim.m_slope;
}

void Player::gunShot(bool accurate) {
    int damage = 5 * (getGame()->m_rng.random(pr_gunshot) % 3 + 1);
    Angle angle = mo->angle;

    if (!accurate) { // killough 5/5/98: remove dependence on order of evaluation:
        int t = getGame()->m_rng.random(pr_misfire);
        angle.m_value += (t - getGame()->m_rng.random(pr_misfire)) << 18;
    }

    getGame()->m_map.lineAttack(mo.get(), angle, MISSILERANGE, getGame()->m_bulletSlope, damage);
}

void Player::weaponReady(Player& player, PspDef& psp) {
    // TODO whatever chicken is
    // if (player.chickenTics) { // Change to the chicken beak
    //     P_ActivateBeak(player);
    //     return;
    // }

    Game* game = player.getGame();

    // get out of attack state
    if (player.mo->state >= &game->m_states[game->m_playerClasses[player.pclass].m_attackState] &&
        player.mo->state <= &game->m_states[game->m_playerClasses[player.pclass].m_attackEndState])
        player.mo->setState((Statenum)game->m_playerClasses[player.pclass].m_normalState);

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

    if (player.pendingweapon != wp_nochange || !player.mo->health) {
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

    if (psp.sy > WEAPONTOP) return;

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
    newstate = (Statenum)player.getGame()->m_weaponInfo[player.readyweapon].readystate;

    player.setPsprite(ps_weapon, newstate);
}

void Player::lower(Player& player, PspDef& psp) {
    if (player.chickenTics || player.morphTics) {
        psp.sy = WEAPONBOTTOM;
    } else {
        psp.sy += LOWERSPEED;
    }

    // Is already down.
    if (psp.sy < WEAPONBOTTOM) return;

    // Player is dead.
    if (player.playerstate == PST_DEAD) {
        psp.sy = WEAPONBOTTOM;
        return; // don't bring weapon back up
    }

    // The old weapon has been lowered off the screen,
    // so change the weapon and start raising it

    if (!player.mo->health) { // Player is dead, so keep the weapon off screen.
        player.setPsprite(ps_weapon, player.getGame()->m_nullState);
        return;
    }

    if (player.pendingweapon < NUMWEAPONS || !player.getGame()->isMBF21()) {
        player.readyweapon = player.pendingweapon;
    }

    player.bringUpWeapon();
}

void Player::doRefire(Player& player, PspDef& psp) {
    // CHECK_WEAPON_CODEPOINTER("A_ReFire", player);

    // check for fire
    //  (if a weaponchange is pending, let it go through instead)

    if ((player.cmd.buttons & BT_ATTACK) && player.pendingweapon == wp_nochange && player.mo->health) {
        player.refire++;
        player.fireWeapon();
    } else {
        player.refire = 0;
        player.checkAmmo();
    }
}

void Player::firePistol(Player& player, PspDef& psp) {
    // CHECK_WEAPON_CODEPOINTER("A_FirePistol", player);

    player.mo->startSound(sfx_pistol);

    player.mo->setState(S_PLAY_ATK2);
    player.subtractAmmo(1);

    player.fireSomething(0); // phares
    player.bulletSlope();
    player.gunShot(!player.refire);
}

void Player::fireShotgun(Player& player, PspDef& psp) {
    //   CHECK_WEAPON_CODEPOINTER("A_FireShotgun", player);

    player.mo->startSound(sfx_shotgn);
    player.mo->setState(S_PLAY_ATK2);

    player.subtractAmmo(1);
    player.fireSomething(0); // phares
    player.bulletSlope();
    for (size_t i = 0; i < 7; i++) player.gunShot(false);
}

void Player::fireShotgun2(Player& player, PspDef& psp) {
    // CHECK_WEAPON_CODEPOINTER("A_FireShotgun2", player);

    player.mo->startSound(sfx_dshtgn);
    player.mo->setState(S_PLAY_ATK2);
    player.subtractAmmo(2);
    player.fireSomething(0); // phares
    player.bulletSlope();

    for (size_t i = 0; i < 20; i++) {
        auto& rng = player.getGame()->m_rng;
        int damage = 5 * (rng.random(pr_shotgun) % 3 + 1);
        Angle angle = player.mo->angle;
        // killough 5/5/98: remove dependence on order of evaluation:
        int t = rng.random(pr_shotgun);
        angle.m_value += (t - rng.random(pr_shotgun)) << 19;
        t = rng.random(pr_shotgun);
        player.getGame()->m_map.lineAttack(player.mo.get(),
                                           angle,
                                           MISSILERANGE,
                                           player.getGame()->m_bulletSlope + ((t - rng.random(pr_shotgun)) << 5),
                                           damage);
    }
}

void Player::fireCGun(Player& player, PspDef& psp) {
    bool has_ammo;

    //   CHECK_WEAPON_CODEPOINTER("A_FireCGun", player);

    has_ammo = player.ammo[player.getGame()->m_weaponInfo[player.readyweapon].ammo] || player.cheats & CF_INFINITE_AMMO;

    if (has_ammo || player.getGame()->m_comp[comp_sound]) player.mo->startSound(sfx_pistol);

    if (!has_ammo) return;

    player.mo->setState(S_PLAY_ATK2);
    player.subtractAmmo(1);

    player.fireSomething(psp.state - &player.getGame()->m_states[S_CHAIN1]); // phares

    player.bulletSlope();

    player.gunShot(!player.refire);
}

int Player::armorIncrease(int value) {
    if (getGame()->m_skillInfo->armor_factor) value = Fixed::mul(value, getGame()->m_skillInfo->armor_factor);

    return value;
}

int Player::healthIncrease(int value) {
    if (getGame()->m_skillInfo->health_factor) value = Fixed::mul(value, getGame()->m_skillInfo->health_factor);

    return value;
}

bool Player::giveArmor(int aclass) {
    int hits = armorIncrease(aclass * 100);
    if (armorpoints[ARMOR_ARMOR] >= hits) return false; // don't pick up
    armortype = aclass;
    armorpoints[ARMOR_ARMOR] = hits;
    return true;
}

void Player::giveCard(CardType card) {
    if (cards[card]) return;
    bonuscount = BONUSADD;
    cards[card] = 1;

    if (this == &getGame()->m_players[getGame()->m_consolePlayer]) ravenkeys |= 1 << card;

    // dsda_WatchCard(card);
}

bool Player::giveBody(int num) {
    int max = getGame()->m_maxHealth;
    if (chickenTics) {
        max = MAXCHICKENHEALTH;
    }
    if (morphTics) {
        max = MAXMORPHHEALTH;
    }
    if (playerHealth >= max) {
        return (false);
    }
    playerHealth += healthIncrease(num);
    if (playerHealth > max) {
        playerHealth = max;
    }
    mo->health = playerHealth;
    return true;
}

bool Player::givePower(int power) {
    static const int tics[NUMPOWERS] = {INVULNTICS,
                                        1 /* strength */,
                                        INVISTICS,
                                        IRONTICS,
                                        1 /* allmap */,
                                        INFRATICS,
                                        WPNLEV2TICS,
                                        FLIGHTTICS,
                                        1 /* shield */,
                                        1 /* health2 */,
                                        SPEEDTICS,
                                        MAULATORTICS};

    if (getGame()->isRaven() && tics[power] > 1 && power != pw_ironfeet && power != pw_minotaur &&
        powers[power] > BLINKTHRESHOLD)
        return false;

    switch (power) {
    case pw_invulnerability:
        if (getGame()->isHexen()) {
            mo->flags2 |= MF2_INVULNERABLE;
            if (pclass == PCLASS_MAGE) {
                mo->flags2 |= MF2_REFLECTIVE;
            }
        }
        break;
    case pw_invisibility:
        mo->flags |= MF_SHADOW;
        break;
    case pw_allmap:
        if (powers[pw_allmap]) return false;
        break;
    case pw_strength:
        giveBody(100);
        break;
    case pw_flight:
        mo->flags2 |= MF2_FLY;
        mo->flags |= MF_NOGRAVITY;
        if (mo->z <= mo->floorz) {
            flyheight = 10; // thrust the player in the air a bit
        }
        break;
    }

    if (getGame()->isHexen() && powers[power]) return false;

    // Unless player has infinite duration cheat, set duration (killough)

    if (powers[power] >= 0) powers[power] = tics[power];
    return true;
}

void Player::autoSwitchWeapon(WeaponType weapon) {
    int autoswitch_config = settings::get("game.switch_weapon_on_pickup", true) ? 1 : 0;
    int autoswitch =
        ((getGame()->allowIncompatibility() && !getGame()->m_deathmatch && !getGame()->m_netGame) ? autoswitch_config
                                                                                                  : true);

    if (!autoswitch) return;

    pendingweapon = weapon;
}

bool Player::giveAmmoAutoSwitch(AmmoType ammo, int oldammo) {
    if (getGame()->m_weaponInfo[readyweapon].flags & WPF_AUTOSWITCHFROM &&
        getGame()->m_weaponInfo[readyweapon].ammo != ammo) {
        for (size_t i = NUMWEAPONS - 1; i > readyweapon; --i) {
            if (weaponowned[i] && !(getGame()->m_weaponInfo[i].flags & WPF_NOAUTOSWITCHTO) &&
                getGame()->m_weaponInfo[i].ammo == ammo && getGame()->m_weaponInfo[i].ammopershot > oldammo &&
                getGame()->m_weaponInfo[i].ammopershot <= this->ammo[ammo]) {
                autoSwitchWeapon((WeaponType)i);
                break;
            }
        }
    }

    return true;
}

static WeaponType GetAmmoChange[] = {wp_goldwand, wp_crossbow, wp_blaster, wp_skullrod, wp_phoenixrod, wp_mace};

bool Player::giveAmmo(AmmoType ammo, int num) {
    int oldammo;

    if (ammo == am_noammo) return false;

    // #ifdef RANGECHECK
    //     if (ammo < 0 || ammo > NUMAMMO)
    //         I_Error("P_GiveAmmo: bad type %i", ammo);
    // #endif

    if (this->ammo[ammo] == maxammo[ammo]) return false;

    if (num)
        num *= getGame()->m_clipAmmo[ammo];
    else
        num = getGame()->m_clipAmmo[ammo] / 2;

    if (getGame()->m_skillInfo->ammo_factor) num = Fixed::mul(num, getGame()->m_skillInfo->ammo_factor);

    oldammo = this->ammo[ammo];
    this->ammo[ammo] += num;

    if (this->ammo[ammo] > maxammo[ammo]) this->ammo[ammo] = maxammo[ammo];

    if (getGame()->isMBF21()) return giveAmmoAutoSwitch(ammo, oldammo);

    // If non zero ammo, don't change up weapons, player was lower on purpose.
    if (oldammo) return true;

    // We were down to zero, so select a new weapon.
    // Preferences are not user selectable.

    if (getGame()->isHeretic()) {
        if (readyweapon == wp_staff || readyweapon == wp_gauntlets) {
            if (weaponowned[GetAmmoChange[ammo]]) {
                autoSwitchWeapon(GetAmmoChange[ammo]);
            }
        }

        return true;
    }

    switch (ammo) {
    case am_clip:
        if (readyweapon == wp_fist) {
            if (weaponowned[wp_chaingun])
                autoSwitchWeapon(wp_chaingun);
            else
                autoSwitchWeapon(wp_pistol);
        }
        break;

    case am_shell:
        if (readyweapon == wp_fist || readyweapon == wp_pistol)
            if (weaponowned[wp_shotgun]) autoSwitchWeapon(wp_shotgun);
        break;

    case am_cell:
        if (readyweapon == wp_fist || readyweapon == wp_pistol)
            if (weaponowned[wp_plasma]) autoSwitchWeapon(wp_plasma);
        break;

    case am_misl:
        if (readyweapon == wp_fist)
            if (weaponowned[wp_missile]) autoSwitchWeapon(wp_missile);
    default:
        break;
    }
    return true;
}

bool Player::giveWeapon(WeaponType weapon, bool dropped) {
    bool gaveammo;
    bool gaveweapon;

    // if (getGame()->isHeretic())
    //     return Heretic_giveWeapon(weapon);

    if (getGame()->m_netGame && getGame()->m_deathmatch != 2 && !dropped) {
        // leave placed weapons forever on net games
        if (weaponowned[weapon]) return false;

        bonuscount += BONUSADD;
        weaponowned[weapon] = true;

        giveAmmo(getGame()->m_weaponInfo[weapon].ammo, getGame()->m_deathmatch ? 5 : 2);
        autoSwitchWeapon(weapon);
        /* cph 20028/10 - for old-school DM addicts, allow old behavior
       * where only consoleplayer's pickup sounds are heard */
        // displayplayer, not consoleplayer, for viewing multiplayer demos
        if (!getGame()->m_comp[comp_sound])
            getGame()->startSound(mo.get(), sfx_wpnup | PICKUP_SOUND); // killough 4/25/98 TODO sound
        else if (this == &getGame()->m_players[getGame()->m_displayPlayer])
            getGame()->startVoidSound(sfx_wpnup | PICKUP_SOUND);
        return false;
    }

    if (getGame()->m_weaponInfo[weapon].ammo != am_noammo) {
        // give one clip with a dropped weapon,
        // two clips with a found weapon
        gaveammo = giveAmmo(getGame()->m_weaponInfo[weapon].ammo, dropped ? 1 : 2);
    } else
        gaveammo = false;

    if (weaponowned[weapon])
        gaveweapon = false;
    else {
        gaveweapon = true;
        weaponowned[weapon] = true;
        autoSwitchWeapon(weapon);
    }
    return gaveweapon || gaveammo;
}

void Player::touchSpecialThing(Mobj* special, Mobj* toucher) {
    Fixed delta = special->z - toucher->z;

    // if (heretic)
    //     return Heretic_P_TouchSpecialThing(special, toucher);
    // if (hexen)
    //     return Hexen_P_TouchSpecialThing(special, toucher);

    if (delta > toucher->height || delta < -8 * FRACUNIT) return; // out of reach

    int sound = sfx_itemup;

    // Dead thing touching.
    // Can happen with a sliding player corpse.
    if (toucher->health <= 0) return;

    // Identify by sprite.
    switch (special->spritenum) {
        // armor
    case SPR_ARM1:
        if (!giveArmor(getGame()->m_greenArmorClass)) return;
        getGame()->m_messageManager.addPlayerMessage(s_GOTARMOR, this);
        break;

    case SPR_ARM2:
        if (!giveArmor(getGame()->m_blueArmorClass)) return;
        getGame()->m_messageManager.addPlayerMessage(s_GOTMEGA, this);
        break;

        // bonus items
    case SPR_BON1:
        // can go over 100%
        playerHealth += healthIncrease(1);
        if (playerHealth > (getGame()->m_maxHealthBonus)) //e6y
            playerHealth = (getGame()->m_maxHealthBonus); //e6y
        mo->health = playerHealth;
        getGame()->m_messageManager.addPlayerMessage(s_GOTHTHBONUS, this);
        break;

    case SPR_BON2:
        // can go over 100%
        armorpoints[ARMOR_ARMOR] += armorIncrease(1);
        // e6y
        // Doom 1.2 does not do check of armor points on overflow.
        // If you set the "IDKFA Armor" to MAX_INT (DWORD at 0x00064B5A -> FFFFFF7F)
        // and pick up one or more armor bonuses, your armor becomes negative
        // and you will die after reception of any damage since this moment.
        // It happens because the taken health damage depends from armor points
        // if they are present and becomes equal to very large value in this case
        if (armorpoints[ARMOR_ARMOR] > getGame()->m_maxArmor && getGame()->m_compLevel != doom_12_compatibility)
            armorpoints[ARMOR_ARMOR] = getGame()->m_maxArmor;
        // e6y
        // We always give armor type 1 for the armor bonuses;
        // dehacked only affects the GreenArmor.
        if (!armortype)
            armortype = ((!getGame()->hasDemoCompatibility() ||
                          getGame()->m_prboomComp[PC_APPLY_GREEN_ARMOR_CLASS_TO_ARMOR_BONUSES].state)
                             ? getGame()->m_greenArmorClass
                             : 1);
        getGame()->m_messageManager.addPlayerMessage(s_GOTARMBONUS, this);
        break;

    case SPR_SOUL:
        playerHealth += healthIncrease(getGame()->m_soulHealth);
        if (playerHealth > getGame()->m_maxSoul) playerHealth = getGame()->m_maxSoul;
        mo->health = playerHealth;
        getGame()->m_messageManager.addPlayerMessage(s_GOTSUPER, this);
        sound = sfx_getpow;
        break;

    case SPR_MEGA:
        if (WadManager::get()->getGameMode() != commercial) return;
        playerHealth = getGame()->m_megaHealth;
        mo->health = playerHealth;
        // e6y
        // We always give armor type 2 for the megasphere;
        // dehacked only affects the MegaArmor.
        giveArmor(((!getGame()->hasDemoCompatibility() ||
                    getGame()->m_prboomComp[PC_APPLY_BLUE_ARMOR_CLASS_TO_MEGASPHERE].state)
                       ? getGame()->m_blueArmorClass
                       : 2));
        getGame()->m_messageManager.addPlayerMessage(s_GOTMSPHERE, this);
        sound = sfx_getpow;
        break;

        // cards
        // leave cards for everyone
    case SPR_BKEY:
        if (!cards[it_bluecard]) getGame()->m_messageManager.addPlayerMessage(s_GOTBLUECARD, this);
        giveCard(it_bluecard);
        if (!getGame()->m_netGame) break;
        return;

    case SPR_YKEY:
        if (!cards[it_yellowcard]) getGame()->m_messageManager.addPlayerMessage(s_GOTYELWCARD, this);
        giveCard(it_yellowcard);
        if (!getGame()->m_netGame) break;
        return;

    case SPR_RKEY:
        if (!cards[it_redcard]) getGame()->m_messageManager.addPlayerMessage(s_GOTREDCARD, this);
        giveCard(it_redcard);
        if (!getGame()->m_netGame) break;
        return;

    case SPR_BSKU:
        if (!cards[it_blueskull]) getGame()->m_messageManager.addPlayerMessage(s_GOTBLUESKUL, this);
        giveCard(it_blueskull);
        if (!getGame()->m_netGame) break;
        return;

    case SPR_YSKU:
        if (!cards[it_yellowskull]) getGame()->m_messageManager.addPlayerMessage(s_GOTYELWSKUL, this);
        giveCard(it_yellowskull);
        if (!getGame()->m_netGame) break;
        return;

    case SPR_RSKU:
        if (!cards[it_redskull]) getGame()->m_messageManager.addPlayerMessage(s_GOTREDSKULL, this);
        giveCard(it_redskull);
        if (!getGame()->m_netGame) break;
        return;

        // medikits, heals
    case SPR_STIM:
        if (!giveBody(10)) return;
        getGame()->m_messageManager.addPlayerMessage(s_GOTSTIM, this);
        break;

    case SPR_MEDI:
        if (!giveBody(25)) return;

        // if (playerHealth < 50) // cph - 25 + the 25 just added, thanks to Quasar for reporting this bug
        getGame()->m_messageManager.addPlayerMessage(s_GOTMEDINEED, this);
        // else
        getGame()->m_messageManager.addPlayerMessage(s_GOTMEDIKIT, this);
        break;

        // power ups
    case SPR_PINV:
        if (!givePower(pw_invulnerability)) return;
        getGame()->m_messageManager.addPlayerMessage(s_GOTINVUL, this);
        sound = sfx_getpow;
        break;

    case SPR_PSTR:
        if (!givePower(pw_strength)) return;
        getGame()->m_messageManager.addPlayerMessage(s_GOTBERSERK, this);
        if (readyweapon != wp_fist) autoSwitchWeapon(wp_fist);
        sound = sfx_getpow;
        break;

    case SPR_PINS:
        if (!givePower(pw_invisibility)) return;
        getGame()->m_messageManager.addPlayerMessage(s_GOTINVIS, this);
        sound = sfx_getpow;
        break;

    case SPR_SUIT:
        if (!givePower(pw_ironfeet)) return;
        getGame()->m_messageManager.addPlayerMessage(s_GOTSUIT, this);
        sound = sfx_getpow;
        break;

    case SPR_PMAP:
        if (!givePower(pw_allmap)) return;
        getGame()->m_messageManager.addPlayerMessage(s_GOTMAP, this);
        sound = sfx_getpow;
        break;

    case SPR_PVIS:
        if (!givePower(pw_infrared)) return;
        getGame()->m_messageManager.addPlayerMessage(s_GOTVISOR, this);
        sound = sfx_getpow;
        break;

        // ammo
    case SPR_CLIP:
        if (special->flags & MF_DROPPED) {
            if (!giveAmmo(am_clip, 0)) return;
        } else {
            if (!giveAmmo(am_clip, 1)) return;
        }
        getGame()->m_messageManager.addPlayerMessage(s_GOTCLIP, this);
        break;

    case SPR_AMMO:
        if (!giveAmmo(am_clip, 5)) return;
        getGame()->m_messageManager.addPlayerMessage(s_GOTCLIPBOX, this);
        break;

    case SPR_ROCK:
        if (!giveAmmo(am_misl, 1)) return;
        getGame()->m_messageManager.addPlayerMessage(s_GOTROCKET, this);
        break;

    case SPR_BROK:
        if (!giveAmmo(am_misl, 5)) return;
        getGame()->m_messageManager.addPlayerMessage(s_GOTROCKBOX, this);
        break;

    case SPR_CELL:
        if (!giveAmmo(am_cell, 1)) return;
        getGame()->m_messageManager.addPlayerMessage(s_GOTCELL, this);
        break;

    case SPR_CELP:
        if (!giveAmmo(am_cell, 5)) return;
        getGame()->m_messageManager.addPlayerMessage(s_GOTCELLBOX, this);
        break;

    case SPR_SHEL:
        if (!giveAmmo(am_shell, 1)) return;
        getGame()->m_messageManager.addPlayerMessage(s_GOTSHELLS, this);
        break;

    case SPR_SBOX:
        if (!giveAmmo(am_shell, 5)) return;
        getGame()->m_messageManager.addPlayerMessage(s_GOTSHELLBOX, this);
        break;

    case SPR_BPAK:
        if (!backpack) {
            for (size_t i = 0; i < NUMAMMO; i++) maxammo[i] *= 2;
            backpack = true;
        }
        for (size_t i = 0; i < NUMAMMO; i++) giveAmmo((AmmoType)i, 1);
        getGame()->m_messageManager.addPlayerMessage(s_GOTBACKPACK, this);
        break;

        // weapons
    case SPR_BFUG:
        if (!giveWeapon(wp_bfg, false)) return;
        getGame()->m_messageManager.addPlayerMessage(s_GOTBFG9000, this);
        sound = sfx_wpnup;
        break;

    case SPR_MGUN:
        if (!giveWeapon(wp_chaingun, (special->flags & MF_DROPPED) != 0)) return;
        getGame()->m_messageManager.addPlayerMessage(s_GOTCHAINGUN, this);
        sound = sfx_wpnup;
        break;

    case SPR_CSAW:
        if (!giveWeapon(wp_chainsaw, false)) return;
        getGame()->m_messageManager.addPlayerMessage(s_GOTCHAINSAW, this);
        sound = sfx_wpnup;
        break;

    case SPR_LAUN:
        if (!giveWeapon(wp_missile, false)) return;
        getGame()->m_messageManager.addPlayerMessage(s_GOTLAUNCHER, this);
        sound = sfx_wpnup;
        break;

    case SPR_PLAS:
        if (!giveWeapon(wp_plasma, false)) return;
        getGame()->m_messageManager.addPlayerMessage(s_GOTPLASMA, this);
        sound = sfx_wpnup;
        break;

    case SPR_SHOT:
        if (!giveWeapon(wp_shotgun, (special->flags & MF_DROPPED) != 0)) return;
        getGame()->m_messageManager.addPlayerMessage(s_GOTSHOTGUN, this);
        sound = sfx_wpnup;
        break;

    case SPR_SGN2:
        if (!giveWeapon(wp_supershotgun, (special->flags & MF_DROPPED) != 0)) return;
        getGame()->m_messageManager.addPlayerMessage(s_GOTSHOTGUN2, this);
        sound = sfx_wpnup;
        break;

    default:
        utils::abort("Player::touchSpecialThing: Unknown gettable thing");
    }

    if (special->special) {
        getGame()->m_mapFormat->executeLineSpecial(special->special, special->special_args, NULL, 0, mo.get());
        special->special = 0;
    }

    if (special->flags & MF_COUNTITEM) itemcount++;

    if (special->flags2 & MF2_COUNTSECRET) collectSecret();

    getGame()->m_playManager.removeMobj(Mobj::ref(special));
    bonuscount += BONUSADD;

    /* cph 20028/10 - for old-school DM addicts, allow old behavior
   * where only consoleplayer's pickup sounds are heard */
    // displayplayer, not consoleplayer, for viewing multiplayer demos
    if (!getGame()->m_comp[comp_sound])
        getGame()->startSound(mo.get(), sound | PICKUP_SOUND); // killough 4/25/98
    else if (this == &getGame()->m_players[getGame()->m_displayPlayer])
        getGame()->startVoidSound(sound | PICKUP_SOUND);
}

void Player::resetAfterTeleport() {
    getGame()->resetViewInterpolation();
    // R_SmoothPlaying_Reset(player);
}

void Player::checkReload(Player& player, PspDef& psp) {
    if (!player.checkAmmo() && player.getGame()->m_compLevel >= prboom_4_compatibility) {
        /* cph 2002/08/08 - In old Doom, P_CheckAmmo would start the weapon lowering
        * immediately. This was lost in Boom when the weapon switching logic was
        * rewritten. But we must tell Doom that we don't need to complete the
        * reload frames for the weapon here. G_BuildTiccmd will set ->pendingweapon
        * for us later on. */
        player.getGame()->m_boomWeaponStateInjection = true;
        player.setPsprite(ps_weapon, (Statenum)player.getGame()->m_weaponInfo[player.readyweapon].downstate);
    }
}

void Player::gunFlash(Player& player, PspDef& psp) {
    player.mo->setState(S_PLAY_ATK2);
    player.fireSomething(0);
}

std::shared_ptr<Mobj> Player::spawnPlayerMissile(MobjType type) {
    Fixed x, y, z;
    Aim aim;

    Mobj* mo = this->mo.get();

    // see which target is to be aimed at
    doAim(mo->angle, aim, getGame()->hasMBFFeatures() ? MF_FRIEND : 0);

    x = mo->x;
    y = mo->y;

    if (!getGame()->isRaven()) {
        z = mo->z + 4 * 8 * FRACUNIT + aim.m_zOffset;
    } else {
        if (type == HEXEN_MT_LIGHTNING_FLOOR) {
            z = ONFLOORZ;
            aim.m_slope = 0;
        } else if (type == HEXEN_MT_LIGHTNING_CEILING) {
            z = ONCEILINGZ;
            aim.m_slope = 0;
        } else {
            z = mo->z + 4 * 8 * FRACUNIT + aim.m_zOffset;

            if (getGame()->isHexen()) {
                z -= mo->floorclip;
            } else if (mo->flags2 & MF2_FEETARECLIPPED) {
                z -= FOOTCLIPSIZE;
            }
        }
    }
    auto th = getGame()->m_playManager.spawnMobj(x, y, z, type);

    // heretic global MissileMobj
    getGame()->m_missileMobj = th.get();

    if (!getGame()->isHexen() && th->info->m_seesound) th->startSound(th->info->m_seesound);

    th->target = this->mo;
    th->angle = aim.m_angle;

    if (settings::get("game.freeaim", false)) {
        Fixed horizontal_speed;

        horizontal_speed = Fixed::mul(th->info->m_speed, getGame()->m_fineCosine[mo->pitch >> ANGLETOFINESHIFT]);
        th->momx = Fixed::mul(horizontal_speed, getGame()->m_fineCosine[aim.m_angle.m_value >> ANGLETOFINESHIFT]);
        th->momy = Fixed::mul(horizontal_speed, getGame()->m_fineSine[aim.m_angle.m_value >> ANGLETOFINESHIFT]);
        th->momz = Fixed::mul(th->info->m_speed, -getGame()->m_fineSine[mo->pitch >> ANGLETOFINESHIFT]);
    } else {
        th->momx = Fixed::mul(th->info->m_speed, getGame()->m_fineCosine[aim.m_angle.m_value >> ANGLETOFINESHIFT]);
        th->momy = Fixed::mul(th->info->m_speed, getGame()->m_fineSine[aim.m_angle.m_value >> ANGLETOFINESHIFT]);
        th->momz = Fixed::mul(th->info->m_speed, aim.m_slope);
    }

    if (getGame()->isHexen()) {
        if (th->type == HEXEN_MT_MWAND_MISSILE ||
            th->type == HEXEN_MT_CFLAME_MISSILE) { // Ultra-fast ripper spawning missile
            th->x += (th->momx >> 3);
            th->y += (th->momy >> 3);
            th->z += (th->momz >> 3);
        } else { // Normal missile
            th->x += (th->momx >> 1);
            th->y += (th->momy >> 1);
            th->z += (th->momz >> 1);
        }
        if (!getGame()->m_map.tryMove(th.get(), th->x, th->y, false)) { // Exploded immediately
            th->explodeMissile();
            return (NULL);
        }
        return (th);
    }

    // heretic - return missile if it's ok
    return th->checkMissileSpawn() ? th : nullptr;
}

void Player::fireMissile(Player& player, PspDef& psp) {
    player.subtractAmmo(1);
    player.spawnPlayerMissile(MT_ROCKET);
}

void Player::fireBFG(Player& player, PspDef& psp) {
    player.subtractAmmo(player.getGame()->m_bfgCells);
    player.spawnPlayerMissile(MT_BFG);
}

void Player::saw(Player& player, PspDef& psp) {
    int slope, damage, range;
    int t;

    Game* game = player.getGame();
    auto& map = game->m_map;
    Mobj* mo = player.mo.get();

    // CHECK_WEAPON_CODEPOINTER("A_Saw", player);

    damage = 2 * (game->m_rng.random(pr_saw) % 10 + 1);
    Angle angle = player.mo->angle;
    // killough 5/5/98: remove dependence on order of evaluation:
    t = game->m_rng.random(pr_saw);
    angle.m_value += (t - game->m_rng.random(pr_saw)) << 18;

    // Use meleerange + 1 so that the puff doesn't skip the flash
    range = (game->isMBF21() ? mo->info->m_meleerange : MELEERANGE) + 1;

    /* killough 8/2/98: make autoaiming prefer enemies */
    if (!game->hasMBFFeatures() || (slope = map.aimLineAttack(mo, angle, range, MF_FRIEND), !map.m_lineTarget))
        slope = map.aimLineAttack(mo, angle, range, 0);

    map.lineAttack(mo, angle, range, slope, damage);

    if (!map.m_lineTarget) {
        mo->startSound(sfx_sawful);
        return;
    }

    mo->startSound(sfx_sawhit);

    // turn to face target
    angle = game->pointToAngle2(mo->x, player.mo->y, map.m_lineTarget->x, map.m_lineTarget->y);

    if (angle - mo->angle > ANG180) {
        if (angle - mo->angle < -ANG90 / 20)
            mo->angle = angle + ANG90 / 21;
        else
            mo->angle.m_value -= ANG90 / 20;
    } else {
        if (angle - mo->angle > ANG90 / 20)
            mo->angle = angle - ANG90 / 21;
        else
            mo->angle.m_value += ANG90 / 20;
    }

    mo->flags |= MF_JUSTATTACKED;
    // R_SmoothPlaying_Reset(player); // e6y
}

void Player::firePlasma(Player& player, PspDef& psp) {
    player.subtractAmmo(1);
    player.fireSomething(player.getGame()->m_rng.random(pr_plasma) & 1);
    player.spawnPlayerMissile(MT_PLASMA);
}

void Player::punch(Player& player, PspDef& psp) {
    Angle angle;
    int t, slope, damage, range;

    Game* game = player.getGame();
    Mobj* mo = player.mo.get();

    // CHECK_WEAPON_CODEPOINTER("A_Punch", player);

    damage = (game->m_rng.random(pr_punch) % 10 + 1) << 1;

    if (player.powers[pw_strength]) damage *= 10;

    angle = mo->angle;

    // killough 5/5/98: remove dependence on order of evaluation:
    t = game->m_rng.random(pr_punchangle);
    angle.m_value += (t - game->m_rng.random(pr_punchangle)) << 18;

    range = (game->isMBF21() ? mo->info->m_meleerange : MELEERANGE);

    /* killough 8/2/98: make autoaiming prefer enemies */
    if (!game->hasMBFFeatures() ||
        (slope = game->m_map.aimLineAttack(mo, angle, range, MF_FRIEND), !game->m_map.m_lineTarget))
        slope = game->m_map.aimLineAttack(mo, angle, range, 0);

    game->m_map.lineAttack(mo, angle, range, slope, damage);

    if (!game->m_map.m_lineTarget) return;

    mo->startSound(sfx_punch);

    // turn to face target

    mo->angle = game->pointToAngle2(mo->x, mo->y, game->m_map.m_lineTarget->x, game->m_map.m_lineTarget->y);
    // R_SmoothPlaying_Reset(player); // e6y
}

void Player::openShotgun2(Player& player, PspDef& psp) {
    player.mo->startSound(sfx_dbopn);
}

void Player::loadShotgun2(Player& player, PspDef& psp) {
    player.mo->startSound(sfx_dbload);
}

void Player::closeShotgun2(Player& player, PspDef& psp) {
    player.mo->startSound(sfx_dbcls);
    doRefire(player, psp);
}

void Player::bfgSound(Player& player, PspDef& psp) {
    player.mo->startSound(sfx_bfg);
}

void Player::fireOldBFG(Player& player, PspDef& psp) {
    int type = MT_PLASMA1;
    Mobj* mo = player.mo.get();

    Game* game = player.getGame();
    auto& map = game->m_map;

    if (game->m_compLevel < mbf_compatibility) return;

    // CHECK_WEAPON_CODEPOINTER("A_FireOldBFG", player);

    if (game->m_weaponRecoil && !(mo->flags & MF_NOCLIP))
        player.forwardThrust(ANG180 + mo->angle, 512 * g_recoilValues[wp_plasma]);

    player.subtractAmmo(1);

    player.extralight = 2;

    do {
        Angle an = mo->angle;
        Angle an1 = ((game->m_rng.random(pr_bfg) & 127) - 64) * (ANG90 / 768) + an;
        Angle an2 = ((game->m_rng.random(pr_bfg) & 127) - 64) * (ANG90 / 640) + ANG90;
        int autoaim = 0;

        if (autoaim /* || !beta_emulation*/) {
            // killough 8/2/98: make autoaiming prefer enemies
            uint64_t mask = game->hasMBFFeatures() ? MF_FRIEND : 0;
            Fixed slope;
            do {
                slope = map.aimLineAttack(mo, an, 16 * 64 * FRACUNIT, mask);
                if (!map.m_lineTarget) slope = map.aimLineAttack(mo, an.m_value += 1 << 26, 16 * 64 * FRACUNIT, mask);
                if (!map.m_lineTarget) slope = map.aimLineAttack(mo, an.m_value -= 2 << 26, 16 * 64 * FRACUNIT, mask);
                if (!map.m_lineTarget) slope = 0, an = mo->angle;
            } while (mask && (mask = 0, !map.m_lineTarget)); // killough 8/2/98
            an1.m_value += an - mo->angle;
            an2.m_value += game->m_tanToAngle[slope >> DBITS];
        }

        auto th = game->m_playManager.spawnMobj(
            mo->x, mo->y, mo->z + 62 * FRACUNIT - player.psprites[ps_weapon].sy, (MobjType)type);
        th->target = Mobj::ref(mo);
        th->angle = an1;
        th->momx = game->m_fineCosine[an1 >> ANGLETOFINESHIFT] * 25;
        th->momy = game->m_fineSine[an1 >> ANGLETOFINESHIFT] * 25;
        th->momz = game->m_fineTangent[an2 >> ANGLETOFINESHIFT] * 25;
        th->checkMissileSpawn();
    } while ((type != MT_PLASMA2) && (type = MT_PLASMA2)); //killough: obfuscated!
}

void Player::applySectorDamage(int damage, int leak) {
    if (!powers[pw_ironfeet] || (leak && getGame()->m_rng.random(pr_slimehurt) < leak)) {
        if (!(getGame()->m_playManager.m_levelTime & 0x1f)) dealDamage(mo.get(), nullptr, nullptr, damage);
    }
}

void Player::applySectorDamageEndLevel() {
    if (getGame()->m_comp[comp_god]) cheats &= ~CF_GODMODE;

    if (!(getGame()->m_playManager.m_levelTime & 0x1f)) mo->dealDamage(nullptr, nullptr, 20);

    if (mo->health <= 10) getGame()->exitLevel(0);
}

void Player::collectSecret() {
    secretcount++;
    getGame()->startVoidSound(getGame()->m_sfxSecret);
    // this works well enough don't want to add custom messages
    getGame()->m_messageManager.addPlayerMessage("A secret is revealed!", this);
}

void Player::weaponProjectile(Player& player, PspDef& psp) {
    Game* game = player.getGame();
    auto& map = game->m_map;

    // CHECK_WEAPON_CODEPOINTER("A_WeaponProjectile", player); TODO

    if (!game->isMBF21() || !psp.state || !psp.state->m_args[0]) return;

    int type = psp.state->m_args[0] - 1;
    int angle = psp.state->m_args[1];
    int pitch = psp.state->m_args[2];
    int spawnofs_xy = psp.state->m_args[3];
    int spawnofs_z = psp.state->m_args[4];

    auto mo = player.spawnPlayerMissile((MobjType)type);
    if (!mo) return;

    // adjust angle
    mo->angle.m_value += (unsigned int)(((int64_t)angle << 16) / 360);
    int an = mo->angle >> ANGLETOFINESHIFT;
    mo->momx = Fixed::mul(mo->info->m_speed, game->m_fineCosine[an]);
    mo->momy = Fixed::mul(mo->info->m_speed, game->m_fineSine[an]);

    // adjust pitch (approximated, using Doom's ye olde
    // finetangent table; same method as autoaim)
    mo->momz += Fixed::mul(mo->info->m_speed, game->degToSlope(pitch));

    // adjust position
    an = (player.mo->angle - ANG90) >> ANGLETOFINESHIFT;
    mo->x += Fixed::mul(spawnofs_xy, game->m_fineCosine[an]);
    mo->y += Fixed::mul(spawnofs_xy, game->m_fineSine[an]);
    mo->z += spawnofs_z;

    // set tracer to the player's autoaim target,
    // so player seeker missiles prioritizing the
    // baddie the player is actually aiming at. ;)
    mo->tracer = Mobj::ref(map.m_lineTarget);
}

void Player::weaponBulletAttack(Player& player, PspDef& psp) {
    Game* game = player.getGame();
    auto& map = game->m_map;

    // CHECK_WEAPON_CODEPOINTER("A_WeaponBulletAttack", player); TODO

    if (!game->isMBF21() || !psp.state) return;

    int hspread = psp.state->m_args[0];
    int vspread = psp.state->m_args[1];
    int numbullets = psp.state->m_args[2];
    int damagebase = psp.state->m_args[3];
    int damagemod = psp.state->m_args[4];

    player.bulletSlope();

    for (int i = 0; i < numbullets; i++) {
        int damage = (game->m_rng.random(pr_mbf21) % damagemod + 1) * damagebase;
        int angle = (int)player.mo->angle + game->m_rng.randomHitscanAngle(pr_mbf21, hspread);
        int slope = game->m_bulletSlope + game->m_rng.randomHitscanSlope(pr_mbf21, vspread);

        map.lineAttack(player.mo.get(), angle, MISSILERANGE, slope, damage);
    }
}

void Player::weaponMeleeAttack(Player& player, PspDef& psp) {
    Game* game = player.getGame();
    auto& map = game->m_map;

    // CHECK_WEAPON_CODEPOINTER("A_WeaponMeleeAttack", player); TODO

    if (!game->isMBF21() || !psp.state) return;

    Mobj* mo = player.mo.get();

    int damagebase = psp.state->m_args[0];
    int damagemod = psp.state->m_args[1];
    int zerkfactor = psp.state->m_args[2];
    int hitsound = psp.state->m_args[3];
    int range = psp.state->m_args[4];

    if (range == 0) range = mo->info->m_meleerange;

    int damage = (game->m_rng.random(pr_mbf21) % damagemod + 1) * damagebase;

    if (player.powers[pw_strength]) damage = (damage * zerkfactor) >> FRACBITS;

    // slight randomization; weird vanillaism here. :P
    Angle angle = mo->angle;

    int t = game->m_rng.random(pr_mbf21);
    angle.m_value += (t - game->m_rng.random(pr_mbf21)) << 18;

    // make autoaim prefer enemies
    int slope = map.aimLineAttack(mo, angle, range, MF_FRIEND);
    if (!map.m_lineTarget) slope = map.aimLineAttack(mo, angle, range, 0);

    // attack
    map.lineAttack(mo, angle, range, slope, damage);

    // missed? ah, welp.
    if (!map.m_lineTarget) return;

    // un-missed!
    mo->startSound(hitsound);

    // turn to face target
    mo->angle = game->pointToAngle2(mo->x, mo->y, map.m_lineTarget->x, map.m_lineTarget->y);

    // R_SmoothPlaying_Reset(player); TODO
}

void Player::weaponSound(Player& player, PspDef& psp) {
    Game* game = player.getGame();

    // CHECK_WEAPON_CODEPOINTER("A_WeaponSound", player); TODO

    if (!game->isMBF21() || !psp.state) return;

    if (psp.state->m_args[1]) {
        game->startSound(nullptr, psp.state->m_args[0]);
    }
    player.mo->startSound(psp.state->m_args[0]);
}

void Player::weaponAlert(Player& player, PspDef& psp) {
    Game* game = player.getGame();

    // CHECK_WEAPON_CODEPOINTER("A_WeaponAlert", player); TODO

    if (!game->isMBF21() || !psp.state) return;

    game->m_map.noiseAlert(player.mo.get(), player.mo.get());
}

void Player::weaponJump(Player& player, PspDef& psp) {
    Game* game = player.getGame();

    // CHECK_WEAPON_CODEPOINTER("A_WeaponJump", player); TODO

    if (!game->isMBF21() || !psp.state) return;

    if (game->m_rng.random(pr_mbf21) < psp.state->m_args[1]) player.setPspritePtr(psp, (Statenum)psp.state->m_args[0]);
}

void Player::consumeAmmo(Player& player, PspDef& psp) {
    Game* game = player.getGame();

    // CHECK_WEAPON_CODEPOINTER("A_ConsumeAmmo", player); TODO

    if (!game->isMBF21()) return;

    AmmoType type = game->m_weaponInfo[player.readyweapon].ammo;

    if (player.cheats & CF_INFINITE_AMMO || !psp.state || type == am_noammo) return;

    int amount;
    if (psp.state->m_args[0] != 0)
        amount = psp.state->m_args[0];
    else
        amount = game->m_weaponInfo[player.readyweapon].ammopershot;

    if (player.ammo[type] >= amount)
        player.ammo[type] -= amount;
    else
        player.ammo[type] = 0;
}

void Player::checkAmmo(Player& player, PspDef& psp) {
    Game* game = player.getGame();

    // CHECK_WEAPON_CODEPOINTER("A_CheckAmmo", player); TODO

    if (!game->isMBF21()) return;

    AmmoType type = game->m_weaponInfo[player.readyweapon].ammo;

    if (!psp.state || type == am_noammo) return;

    int amount;
    if (psp.state->m_args[1] != 0)
        amount = psp.state->m_args[1];
    else
        amount = game->m_weaponInfo[player.readyweapon].ammopershot;

    if (player.ammo[type] < amount) player.setPspritePtr(psp, (Statenum)psp.state->m_args[0]);
}

void Player::refireTo(Player& player, PspDef& psp) {
    Game* game = player.getGame();

    // CHECK_WEAPON_CODEPOINTER("A_RefireTo", player); TODO

    if (!game->isMBF21() || !psp.state) return;

    if ((psp.state->m_args[1] || player.checkAmmo()) && (player.cmd.buttons & BT_ATTACK) &&
        (player.pendingweapon == wp_nochange && player.mo->health)) {
        player.setPspritePtr(psp, (Statenum)psp.state->m_args[0]);
    }
}

void Player::gunFlashTo(Player& player, PspDef& psp) {
    Game* game = player.getGame();

    // CHECK_WEAPON_CODEPOINTER("A_GunFlashTo", player); TODO

    if (!game->isMBF21() || !psp.state) return;

    if (!psp.state->m_args[1]) player.mo->setState(S_PLAY_ATK2);

    player.setPsprite(ps_flash, (Statenum)psp.state->m_args[0]);
}

void Player::finishLevel() {
    // finish_level_behaviour_t flb;

    // G_FinishLevelBehaviour(&flb, p);

    // if (flb.set_one_artifact) {
    //     for (i = 0; i < p->inventorySlotNum; i++) {
    //         p->inventory[i].count = 1;
    //     }
    //     p->artifactCount = p->inventorySlotNum;
    // }

    // if (flb.use_flight_artifact) {
    //     for (i = 0; i < flb.use_flight_count; i++) {
    //         if (hexen) p->powers[pw_flight] = 0;

    //         P_PlayerUseArtifact(p, flb.use_flight_artifact);
    //     }
    // }

    if (this->chickenTics || this->morphTics) {
        this->readyweapon = (WeaponType)mo->special1.i; // Restore weapon
        this->chickenTics = 0;
        this->morphTics = 0;
    }

    this->lookdir = 0;
    this->rain1 = nullptr;
    this->rain2 = nullptr;
    this->attacker = nullptr;
    this->poisoner = nullptr;

    // if (!getGame()->isHexen() || (getGame()->isHexen() && dsda_MapCluster(gamemap) != dsda_MapCluster(leave_data.map))) this->ravenkeys = 0;

    memset(this->powers, 0, sizeof this->powers);
    // if (flb.flight_carryover) this->powers[pw_flight] = flb.flight_carryover;

    /*if (flb.remove_cards)*/ memset(this->cards, 0, sizeof this->cards);

    // TODO: need to understand the life cycle of this->mo in hexen
    if (getGame()->isHexen()) mo->flags &= ~MF_SHADOW; // Remove invisibility

    this->extralight = 0; // cancel gun flashes
    this->fixedcolormap = 0; // cancel ir gogles
    this->damagecount = 0; // no palette changes
    this->bonuscount = 0;
    this->poisoncount = 0;
}

// The first set is where the weapon preferences from             // killough,
// default.cfg are stored. These values represent the keys used   // phares
// in DOOM2 to bring up the weapon, i.e. 6 = plasma gun. These    //    |
// are NOT the wp_* constants.                                    //    V

int weapon_preferences[2][NUMWEAPONS + 1] = {
    {6, 9, 4, 3, 2, 8, 5, 7, 1, 0}, // !compatibility preferences
    {6, 9, 4, 3, 2, 8, 5, 7, 1, 0}, //  compatibility preferences
};

WeaponType Player::switchWeaponMBF21() {
    WeaponType checkweapon{};
    int* prefer = weapon_preferences[0];
    WeaponType currentweapon = this->readyweapon;
    WeaponType newweapon = currentweapon;
    int i = NUMWEAPONS + 1;
    GameMode gamemode = WadManager::get()->getGameMode();
    Game* game = getGame();

    do {
        checkweapon = wp_nochange;
        switch (*prefer++) {
        case 1:
            if (!this->powers[pw_strength]) // allow chainsaw override
                break;
            // fallthrough
        case 0:
            checkweapon = wp_fist;
            break;
        case 2:
            checkweapon = wp_pistol;
            break;
        case 3:
            checkweapon = wp_shotgun;
            break;
        case 4:
            checkweapon = wp_chaingun;
            break;
        case 5:
            checkweapon = wp_missile;
            break;
        case 6:
            if (gamemode != shareware) checkweapon = wp_plasma;
            break;
        case 7:
            if (gamemode != shareware) checkweapon = wp_bfg;
            break;
        case 8:
            checkweapon = wp_chainsaw;
            break;
        case 9:
            if (gamemode == commercial) checkweapon = wp_supershotgun;
            break;
        }

        if (checkweapon != wp_nochange && this->weaponowned[checkweapon]) {
            AmmoType ammotype = game->m_weaponInfo[checkweapon].ammo;
            if (ammotype == am_noammo || this->ammo[ammotype] >= game->m_weaponInfo[checkweapon].ammopershot)
                newweapon = checkweapon;
        }
    } while (newweapon == currentweapon && --i);
    return newweapon;
}

// P_SwitchWeapon checks current ammo levels and gives you the
// most preferred weapon with ammo. It will not pick the currently
// raised weapon. When called from P_CheckAmmo this won't matter,
// because the raised weapon has no ammo anyway. When called from
// G_BuildTiccmd you want to toggle to a different weapon regardless.

WeaponType Player::switchWeapon() {
    // [XA] use fixed behavior for mbf21. no need
    // for a discrete compat option for this, as
    // it doesn't impact demo playback (weapon
    // switches are saved in the demo itself)
    Game* game = getGame();

    if (game->isMBF21()) return switchWeaponMBF21();

    int* prefer = weapon_preferences[game->hasDemoCompatibility() != 0]; // killough 3/22/98
    WeaponType currentweapon = this->readyweapon;
    WeaponType newweapon = currentweapon;
    int i = NUMWEAPONS + 1; // killough 5/2/98
    GameMode gamemode = WadManager::get()->getGameMode();

    // Fix weapon switch logic in vanilla (example: chainsaw with ammo)
    if (game->hasDemoCompatibility()) currentweapon = newweapon = wp_nochange;

    // killough 2/8/98: follow preferences and fix BFG/SSG bugs

    do switch (*prefer++) {
        case 1:
            if (!this->powers[pw_strength]) // allow chainsaw override
                break;
            // fallthrough
        case 0:
            newweapon = wp_fist;
            break;
        case 2:
            if (this->ammo[am_clip]) newweapon = wp_pistol;
            break;
        case 3:
            if (this->weaponowned[wp_shotgun] && this->ammo[am_shell]) newweapon = wp_shotgun;
            break;
        case 4:
            if (this->weaponowned[wp_chaingun] && this->ammo[am_clip]) newweapon = wp_chaingun;
            break;
        case 5:
            if (this->weaponowned[wp_missile] && this->ammo[am_misl]) newweapon = wp_missile;
            break;
        case 6:
            if (this->weaponowned[wp_plasma] && this->ammo[am_cell] && gamemode != shareware) newweapon = wp_plasma;
            break;
        case 7:
            if (this->weaponowned[wp_bfg] && gamemode != shareware &&
                this->ammo[am_cell] >= (game->hasDemoCompatibility() ? 41 : 40))
                newweapon = wp_bfg;
            break;
        case 8:
            if (this->weaponowned[wp_chainsaw]) newweapon = wp_chainsaw;
            break;
        case 9:
            if (this->weaponowned[wp_supershotgun] && gamemode == commercial &&
                this->ammo[am_shell] >= (game->hasDemoCompatibility() ? 3 : 2))
                newweapon = wp_supershotgun;
            break;
        }
    while (newweapon == currentweapon && --i); // killough 5/2/98
    return newweapon;
}

}