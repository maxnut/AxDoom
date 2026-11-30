#include "ticcmd_builder.hpp"
#include "app.hpp"
#include "doom/defs.hpp"
#include "doom/event.hpp"
#include "doom/ticcmd.hpp"
#include "engine/core/input.hpp"
#include "game.hpp"
#include "settings.hpp"
#include "utils.hpp"
#include "wad_manager.hpp"

#include <variant>

namespace doom {

constexpr int SLOWTURNTICS = 6;
constexpr short QUICKREVERSE = (short)32768;

static inline signed char fudgef(signed char b) {
    /*e6y
  static int c;
  if (!b || !demo_compatibility || longtics) return b;
  if (++c & 0x1f) return b;
  b |= 1; if (b>2) b-=2;*/
    return b;
}

void TicCmdBuilder::buildTicCmd(TicCmd& cmd) {
    bool strictInput = false;
    setSpeed(false);

    cmd = TicCmd();

    if (m_game->m_demoPlayback && m_game->m_demoRecording) {
        resetMotion();
        return;
    }

    PlayerInfo& cinfo = m_game->m_playerInfo[m_game->m_consolePlayer];
    Player& cplayer = m_game->m_players[m_game->m_consolePlayer];

    auto& input = m_game->m_input;

    bool autoRun = true;
    bool strafe = utils::isKeybindHeld(Keybind::Strafe, m_game->m_input);
    bool speed = utils::isKeybindHeld(Keybind::Walk, m_game->m_input) ? !autoRun : autoRun;
    if (!settings::get("game.autorun", true)) speed = !speed;

    int forward = 0, side = 0;

    if (utils::isKeybindHeld(Keybind::TurnLeft, m_game->m_input) ||
        utils::isKeybindHeld(Keybind::TurnRight, m_game->m_input)) {
        m_turnHeld++;
    } else {
        m_turnHeld = 0;
    }

    int tspeed;

    if (m_turnHeld < SLOWTURNTICS)
        tspeed = 2; // slow turn
    else
        tspeed = speed;

    // turn 180 degrees in one keystroke?
    if (utils::isKeybindPressed(Keybind::Turn180, m_game->m_input)) {
        if (!strafe && !strictInput) {
            // if (strictInput)
            //     doom_printf("180 key disabled by strict mode");
            // else
            cmd.angleturn += QUICKREVERSE;
        }
    }

    // let movement keys cancel each other out

    if (strafe) {
        if (utils::isKeybindHeld(Keybind::TurnRight, m_game->m_input)) side += m_sideMove[speed];
        if (utils::isKeybindHeld(Keybind::TurnLeft, m_game->m_input)) side -= m_sideMove[speed];
    } else {
        if (utils::isKeybindHeld(Keybind::TurnRight, m_game->m_input)) cmd.angleturn -= m_angleTurn[tspeed];
        if (utils::isKeybindHeld(Keybind::TurnLeft, m_game->m_input)) cmd.angleturn += m_angleTurn[tspeed];
    }

    if (utils::isKeybindHeld(Keybind::MoveForwards, m_game->m_input)) forward += m_forwardMove[speed];
    if (utils::isKeybindHeld(Keybind::MoveBackwards, m_game->m_input)) forward -= m_forwardMove[speed];
    if (utils::isKeybindHeld(Keybind::MoveRight, m_game->m_input)) side += m_sideMove[speed];
    if (utils::isKeybindHeld(Keybind::MoveLeft, m_game->m_input)) side -= m_sideMove[speed];

    // if (raven) {
    //     int lspeed;
    //     int look, arti;
    //     int flyheight;

    //     look = arti = flyheight = 0;

    //     if (dsda_InputActive(dsda_input_lookdown) || dsda_InputActive(dsda_input_lookup)) {
    //         ++lookheld;
    //     } else {
    //         lookheld = 0;
    //     }
    //     if (lookheld < SLOWTURNTICS) {
    //         lspeed = 1;
    //     } else {
    //         lspeed = 2;
    //     }

    //     // Look up/down/center keys
    //     if (dsda_InputActive(dsda_input_lookup)) {
    //         look = lspeed;
    //     }
    //     if (dsda_InputActive(dsda_input_lookdown)) {
    //         look = -lspeed;
    //     }

    //     if (dsda_InputActive(dsda_input_lookcenter)) {
    //         look = TOCENTER;
    //     }

    //     // Fly up/down/drop keys
    //     if (dsda_InputActive(dsda_input_flyup)) {
    //         flyheight = 5; // note that the actual flyheight will be twice this
    //     }
    //     if (dsda_InputActive(dsda_input_flydown)) {
    //         flyheight = -5;
    //     }
    //     if (dsda_InputActive(dsda_input_flycenter)) {
    //         flyheight = TOCENTER;
    //         look = TOCENTER;
    //     }

    //     // Use artifact key
    //     if (dsda_InputTickActivated(dsda_input_use_artifact)) {
    //         if (inventory) {
    //             players[consoleplayer].readyArtifact = players[consoleplayer].inventory[inv_ptr].type;
    //             inventory = false;
    //             cmd.arti = 0;
    //         } else {
    //             cmd.arti |= players[consoleplayer].inventory[inv_ptr].type & AFLAG_MASK;
    //         }
    //     }

    //     if (hexen) {
    //         extern int mn_SuicideConsole;

    //         if (dsda_InputActive(dsda_input_jump)) {
    //             cmd.arti |= AFLAG_JUMP;
    //         }

    //         if (mn_SuicideConsole) {
    //             cmd.arti |= AFLAG_SUICIDE;
    //             mn_SuicideConsole = false;
    //         }

    //         if (!cmd.arti) {
    //             if (dsda_InputTickActivated(dsda_input_arti_ring)) {
    //                 cmd.arti = hexen_arti_invulnerability;
    //             } else if (dsda_InputTickActivated(dsda_input_arti_quartz) && players[consoleplayer].mo &&
    //                        players[consoleplayer].mo->health < MAXHEALTH) {
    //                 cmd.arti = hexen_arti_health;
    //             } else if (dsda_InputTickActivated(dsda_input_arti_urn)) {
    //                 cmd.arti = hexen_arti_superhealth;
    //             } else if (dsda_InputTickActivated(dsda_input_hexen_arti_incant)) {
    //                 cmd.arti = hexen_arti_healingradius;
    //             } else if (dsda_InputTickActivated(dsda_input_hexen_arti_summon)) {
    //                 cmd.arti = hexen_arti_summon;
    //             } else if (dsda_InputTickActivated(dsda_input_arti_torch)) {
    //                 cmd.arti = hexen_arti_torch;
    //             } else if (dsda_InputTickActivated(dsda_input_arti_morph)) {
    //                 cmd.arti = hexen_arti_egg;
    //             } else if (dsda_InputTickActivated(dsda_input_arti_wings)) {
    //                 cmd.arti = hexen_arti_fly;
    //             } else if (dsda_InputTickActivated(dsda_input_hexen_arti_disk)) {
    //                 cmd.arti = hexen_arti_blastradius;
    //             } else if (dsda_InputTickActivated(dsda_input_hexen_arti_flechette)) {
    //                 cmd.arti = hexen_arti_poisonbag;
    //             } else if (dsda_InputTickActivated(dsda_input_hexen_arti_banishment)) {
    //                 cmd.arti = hexen_arti_teleportother;
    //             } else if (dsda_InputTickActivated(dsda_input_hexen_arti_boots)) {
    //                 cmd.arti = hexen_arti_speed;
    //             } else if (dsda_InputTickActivated(dsda_input_hexen_arti_krater)) {
    //                 cmd.arti = hexen_arti_boostmana;
    //             } else if (dsda_InputTickActivated(dsda_input_hexen_arti_bracers)) {
    //                 cmd.arti = hexen_arti_boostarmor;
    //             } else if (dsda_InputTickActivated(dsda_input_arti_chaosdevice)) {
    //                 cmd.arti = hexen_arti_teleport;
    //             }
    //         }
    //     } else {
    //         if (dsda_InputTickActivated(dsda_input_arti_tome) && !cmd.arti &&
    //             !players[consoleplayer].powers[pw_weaponlevel2]) {
    //             cmd.arti = arti_tomeofpower;
    //         } else if (dsda_InputTickActivated(dsda_input_arti_quartz) && !cmd.arti && players[consoleplayer].mo &&
    //                    players[consoleplayer].mo->health < MAXHEALTH) {
    //             cmd.arti = arti_health;
    //         } else if (dsda_InputTickActivated(dsda_input_arti_urn) && !cmd.arti) {
    //             cmd.arti = arti_superhealth;
    //         } else if (dsda_InputTickActivated(dsda_input_arti_bomb) && !cmd.arti) {
    //             cmd.arti = arti_firebomb;
    //         } else if (dsda_InputTickActivated(dsda_input_arti_ring) && !cmd.arti) {
    //             cmd.arti = arti_invulnerability;
    //         } else if (dsda_InputTickActivated(dsda_input_arti_chaosdevice) && !cmd.arti) {
    //             cmd.arti = arti_teleport;
    //         } else if (dsda_InputTickActivated(dsda_input_arti_shadowsphere) && !cmd.arti) {
    //             cmd.arti = arti_invisibility;
    //         } else if (dsda_InputTickActivated(dsda_input_arti_wings) && !cmd.arti) {
    //             cmd.arti = arti_fly;
    //         } else if (dsda_InputTickActivated(dsda_input_arti_torch) && !cmd.arti) {
    //             cmd.arti = arti_torch;
    //         } else if (dsda_InputTickActivated(dsda_input_arti_morph) && !cmd.arti) {
    //             cmd.arti = arti_egg;
    //         }
    //     }

    //     if (players[consoleplayer].playerstate == PST_LIVE && !dsda_FreeAim()) {
    //         if (look < 0) {
    //             look += 16;
    //         }
    //         cmd.lookfly = look;
    //     }
    //     if (flyheight < 0) {
    //         flyheight += 16;
    //     }
    //     cmd.lookfly |= flyheight << 4;
    // }

    // if (dsda_AllowJumping()) {
    //     if (!hexen && dsda_InputActive(dsda_input_jump)) {
    //         dsda_QueueExCmdJump();
    //     }
    // }

    bool freeAim = settings::get("game.freeaim", false);

    if (cinfo.m_inGame && cplayer.mo->pitch && !freeAim) {
        queueExCmdLook(XC_LOOK_RESET);
    }

    if (freeAim) {
        short look = m_mouseLookY;

        if (look) {
            // if (players[consoleplayer].mo && !V_IsOpenGLMode()) {
            //     int target_look = players[consoleplayer].mo->pitch + (look << 16);

            //     if (target_look < (int)raven_angle_up_limit)
            //         look = (raven_angle_up_limit - players[consoleplayer].mo->pitch) >> 16;

            //     if (target_look > (int)raven_angle_down_limit)
            //         look = (raven_angle_down_limit - players[consoleplayer].mo->pitch) >> 16;
            // }

            queueExCmdLook(look);
        }
    }

    if (utils::isKeybindHeld(Keybind::Shoot, m_game->m_input)) {
        cmd.buttons |= BT_ATTACK;
    }

    // if (dsda_InputActive(dsda_input_use) || dsda_InputTickActivated(dsda_input_use)) { TODO what?
    if (utils::isKeybindPressed(Keybind::Use, m_game->m_input)) {
        // if (!dsda_DeathUseNothingInDemo())
        cmd.buttons |= BT_USE;
        // clear double clicks if hit use button
        m_dclicks = 0;
    }

    WeaponType newweapon = WeaponType::NUMWEAPONS;
    {
        GameMode gameMode = WadManager::get()->getGameMode();
        static bool done_autoswitch = false;

        if (!cplayer.attackdown) {
            done_autoswitch = false;
        }

        // Toggle between the top 2 favorite weapons.                   // phares
        // If not currently aiming one of these, switch to              // phares
        // the favorite. Only switch if you possess the weapon.         // phares

        // killough 3/22/98:
        //
        // Perform automatic weapons switch here rather than in p_pspr.c,
        // except in demo_compatibility mode.
        //
        // killough 3/26/98, 4/2/98: fix autoswitch when no weapons are left

        // Make Boom insert only a single weapon change command on autoswitch.
        if ((!m_game->hasDemoCompatibility() && cplayer.attackdown && // killough
             !cplayer.checkAmmo() &&
             (((/*dsda_SwitchWhenAmmoRunsOut() || */ true || m_game->m_boomWeaponStateInjection) && !done_autoswitch) ||
              (cmd.buttons & BT_ATTACK && cplayer.pendingweapon == wp_nochange)))/* ||
            (!m_game->isHexen() && dsda_InputActive(dsda_input_toggleweapon))*/) {
            done_autoswitch = true;
            m_game->m_boomWeaponStateInjection = false;
            newweapon = cplayer.switchWeapon(); // phares
        } else { // phares 02/26/98: Added gamemode checks
            if (m_nextWeapon && cplayer.morphTics == 0) {
                newweapon = nextWeapon(m_nextWeapon);
            } else if (m_game->isHexen()) {
                newweapon = utils::isKeybindPressed(Keybind::Fist, m_game->m_input) ? wp_first
                                                                                    : // killough 5/2/98: reformatted
                    utils::isKeybindPressed(Keybind::Pistol, m_game->m_input)     ? wp_second
                    : utils::isKeybindPressed(Keybind::Shotgun, m_game->m_input)  ? wp_third
                    : utils::isKeybindPressed(Keybind::Chaingun, m_game->m_input) ? wp_fourth
                                                                                  : wp_nochange;
            } else {
                // HERETIC_TODO: fix this
                newweapon = utils::isKeybindPressed(Keybind::Fist, m_game->m_input) ? wp_fist
                                                                                    : // killough 5/2/98: reformatted
                    utils::isKeybindPressed(Keybind::Pistol, m_game->m_input)                            ? wp_pistol
                    : utils::isKeybindPressed(Keybind::Shotgun, m_game->m_input)                         ? wp_shotgun
                    : utils::isKeybindPressed(Keybind::Chaingun, m_game->m_input)                        ? wp_chaingun
                    : utils::isKeybindPressed(Keybind::RocketLauncher, m_game->m_input)                  ? wp_missile
                    : utils::isKeybindPressed(Keybind::Plasma, m_game->m_input) && gameMode != shareware ? wp_plasma
                    : utils::isKeybindPressed(Keybind::BFG, m_game->m_input) && gameMode != shareware    ? wp_bfg
                    : utils::isKeybindPressed(Keybind::Chainsaw, m_game->m_input)                        ? wp_chainsaw
                    : (!m_game->hasDemoCompatibility() && utils::isKeybindPressed(Keybind::SSG, m_game->m_input) &&
                       gameMode == commercial)
                    ? wp_supershotgun
                    : wp_nochange;
            }

            // killough 3/22/98: For network and demo consistency with the
            // new weapons preferences, we must do the weapons switches here
            // instead of in p_user.c. But for old demos we must do it in
            // p_user.c according to the old rules. Therefore demo_compatibility
            // determines where the weapons switch is made.

            // killough 2/8/98:
            // Allow user to switch to fist even if they have chainsaw.
            // Switch to fist or chainsaw based on preferences.
            // Switch to shotgun or SSG based on preferences.

            if (!m_game->hasDemoCompatibility()) {
                // only select chainsaw from '1' if it's owned, it's
                // not already in use, and the player prefers it or
                // the fist is already in use, or the player does not
                // have the berserker strength.

                if (newweapon == wp_fist && cplayer.weaponowned[wp_chainsaw] && cplayer.readyweapon != wp_chainsaw &&
                    (cplayer.readyweapon == wp_fist || !cplayer.powers[pw_strength]/* ||
                     P_WeaponPreferred(wp_chainsaw, wp_fist)*/))
                    newweapon = wp_chainsaw;

                // Select SSG from '3' only if it's owned and the player
                // does not have a shotgun, or if the shotgun is already
                // in use, or if the SSG is not already in use and the
                // player prefers it.

                if (newweapon == wp_shotgun && gameMode == commercial && cplayer.weaponowned[wp_supershotgun] &&
                    (!cplayer.weaponowned[wp_shotgun] || cplayer.readyweapon == wp_shotgun ||
                     (cplayer.readyweapon != wp_supershotgun /*&& P_WeaponPreferred(wp_supershotgun, wp_shotgun)*/)))
                    newweapon = wp_supershotgun;
            }
        }
    }

    // next_weapon = 0;

    if (newweapon != wp_nochange && cplayer.chickenTics == 0) {
        cmd.buttons |= BT_CHANGE;
        cmd.buttons |= newweapon << BT_WEAPONSHIFT;
    }

    // mouse

    // if (dsda_IntConfig(dsda_config_mouse_doubleclick_as_use)) { //e6y
    //     // forward double click
    //     if (dsda_InputMouseBActive(dsda_input_forward) != dclickstate && dclicktime > 1) {
    //         dclickstate = dsda_InputMouseBActive(dsda_input_forward);
    //         if (dclickstate)
    //             dclicks++;
    //         if (dclicks == 2) {
    //             if (!dsda_DeathUseNothingInDemo())
    //                 cmd.buttons |= BT_USE;
    //             dclicks = 0;
    //         } else
    //             dclicktime = 0;
    //     } else if (++dclicktime > 20) {
    //         dclicks = 0;
    //         dclickstate = 0;
    //     }

    //     // strafe double click
    //     bstrafe = dsda_InputMouseBActive(dsda_input_strafe) || dsda_InputJoyBActive(dsda_input_strafe);
    //     if (bstrafe != dclickstate2 && dclicktime2 > 1) {
    //         dclickstate2 = bstrafe;
    //         if (dclickstate2)
    //             dclicks2++;
    //         if (dclicks2 == 2) {
    //             if (!dsda_DeathUseNothingInDemo())
    //                 cmd.buttons |= BT_USE;
    //             dclicks2 = 0;
    //         } else
    //             dclicktime2 = 0;
    //     } else if (++dclicktime2 > 20) {
    //         dclicks2 = 0;
    //         dclickstate2 = 0;
    //     }
    // }

    if (settings::get("game.vert_mouse_movement", false)) {
        forward += m_mousey;
    }

    // dsda_ApplyQuickstartMouseCache(&mousex);

    if (strafe) {
        static double mouseStrafeCarry = 0;
        int delta;
        double true_delta;

        true_delta = mouseStrafeCarry + (double)m_mousex / m_mouseStrafeDivisor;

        delta = (int)true_delta;
        delta = (delta / 2) * 2;
        mouseStrafeCarry = true_delta - delta;

        side += delta;
        side = (side / 2) * 2; // only even values are possible
    } else {
        cmd.angleturn -= m_mousex; /* mead now have enough dynamic range 2-10-00 */
    }

    convertAnalogMotion(speed, forward, side);

    if (!m_game->m_walkCamera.type /* || menuactive*/) //e6y
        resetMotion();

    const int MAXPLMOVE = getMaxPlayerMove();

    if (forward > MAXPLMOVE)
        forward = MAXPLMOVE;
    else if (forward < -MAXPLMOVE)
        forward = -MAXPLMOVE;

    if (side > MAXPLMOVE)
        side = MAXPLMOVE;
    else if (side < -MAXPLMOVE)
        side = -MAXPLMOVE;

    //e6y
    // if (dsda_AlwaysSR50()) {
    //     if (!speed) {
    //         if (side > player_class->forwardmove[0])
    //             side = player_class->forwardmove[0];
    //         else if (side < -player_class->forwardmove[0])
    //             side = -player_class->forwardmove[0];
    //     } else if (!dsda_IntConfig(dsda_config_movement_strafe50onturns) && !strafe && cmd.angleturn) {
    //         if (side > player_class->sidemove[1])
    //             side = player_class->sidemove[1];
    //         else if (side < -player_class->sidemove[1])
    //             side = -player_class->sidemove[1];
    //     }
    // }

    if (cinfo.m_inGame && cplayer.powers[pw_speed] && !cplayer.morphTics) { // Adjust for a player with a speed artifact
        forward = (3 * forward) >> 1;
        side = (3 * side) >> 1;
    }

    if (m_stroller) side = 0;

    cmd.forwardmove += fudgef((signed char)forward);
    cmd.sidemove += side;

    if ((m_game->m_demoRecording && !m_game->m_longTics) || m_game->m_shortTics) {
        // Chocolate Doom Mouse Behaviour
        // Don't discard mouse delta even if value is too small to
        // turn the player this tic
        // if (dsda_IntConfig(dsda_config_mouse_carrytics)) {
        static signed short carry = 0;
        signed short desired_angleturn = cmd.angleturn + carry;
        cmd.angleturn = (desired_angleturn + 128) & 0xff00;
        carry = desired_angleturn - cmd.angleturn;
        // }

        cmd.angleturn = (((cmd.angleturn + 128) >> 8) << 8);
    }

    m_game->m_upmove = 0;
    if (input.isKeyHeld(Key::Page_up)) m_game->m_upmove += m_flySpeed[speed];
    if (input.isKeyHeld(Key::Page_down)) m_game->m_upmove -= m_flySpeed[speed];

    // CPhipps - special events (game new/load/save/pause)
    // TODO special event
    // if (special_event & BT_SPECIAL) {
    //     cmd.buttons = special_event;
    //     special_event = 0;
    // }

    popExCmdQueue(cmd);

    // TODO what
    // if (!dsda_StrictMode()) {
    //     if (leveltime == 0 && totalleveltimes == 0) {
    //         dsda_arg_t* arg;

    //         arg = dsda_Arg(dsda_arg_first_input);
    //         if (arg->found) {
    //             dsda_TrackFeature(uf_buildzero);

    //             cmd.forwardmove = (signed char)arg->value.v_int_array[0];
    //             cmd.sidemove = (signed char)arg->value.v_int_array[1];
    //             cmd.angleturn = (signed short)(arg->value.v_int_array[2] << 8);

    //             dsda_JoinDemoCmd(cmd);
    //         }
    //     }
    // }
}

void TicCmdBuilder::setSpeed(bool reset) {
    static PlayerClass* lastPlayerClass = nullptr;

    PlayerClass* playerClass = &m_game->m_playerClasses[m_game->m_playerInfo[m_game->m_consolePlayer].m_class];

    if (lastPlayerClass == playerClass && !reset) return;

    lastPlayerClass = playerClass;

    m_forwardMove[0] = playerClass->m_forwardMove[0];
    m_forwardMove[1] = playerClass->m_forwardMove[1];

    // if (dsda_AlwaysSR50()) {
    //     m_sideMove[0] = playerClass->m_forwardMove[0];
    //     m_sideMove[1] = playerClass->m_forwardMove[1];
    // } else {
    m_sideMove[0] = playerClass->m_sideMove[0];
    m_sideMove[1] = playerClass->m_sideMove[1];
    // }

    {
        // int turbo_scale = dsda_TurboScale();
        int turbo_scale = 0;

        if (turbo_scale) {
            m_forwardMove[0] = playerClass->m_forwardMove[0] * turbo_scale / 100;
            m_forwardMove[1] = playerClass->m_forwardMove[1] * turbo_scale / 100;
            m_sideMove[0] = m_sideMove[0] * turbo_scale / 100;
            m_sideMove[1] = m_sideMove[1] * turbo_scale / 100;

            if (m_forwardMove[0] > 127) m_forwardMove[0] = 127;

            if (m_forwardMove[1] > 127) m_forwardMove[1] = 127;

            if (m_sideMove[0] > 127) m_sideMove[0] = 127;

            if (m_sideMove[1] > 127) m_sideMove[1] = 127;
        }
    }
}

void TicCmdBuilder::resetMotion() {
    m_mousex = m_mousey = 0;
    m_leftAnalogX = m_leftAnalogY = 0;
}

void TicCmdBuilder::convertAnalogMotion(int speed, int& forward, int& side) {
    if (m_leftAnalogX || m_leftAnalogY) {
        if (m_leftAnalogX > m_sideMove[speed])
            m_leftAnalogX = m_sideMove[speed];
        else if (m_leftAnalogX < -m_sideMove[speed])
            m_leftAnalogX = -m_sideMove[speed];

        if (m_leftAnalogY > m_forwardMove[speed])
            m_leftAnalogY = m_forwardMove[speed];
        else if (m_leftAnalogY < -m_forwardMove[speed])
            m_leftAnalogY = -m_forwardMove[speed];

        forward += m_leftAnalogY;
        side += m_leftAnalogX;
    }
}

int TicCmdBuilder::carryDouble(DoubleCarry c, double value) {
    int truncated_result;
    double true_result;

    true_result = m_doubleCarry[c] + value;
    truncated_result = (int)true_result;
    m_doubleCarry[c] = true_result - truncated_result;

    return truncated_result;
}

void TicCmdBuilder::tick() {
    auto& input = m_game->m_input;
    double mouseSensH = settings::get("camera.sensitivity.horizontal", 20.0f);
    double mouseSensV = settings::get("camera.sensitivity.vertical", 5.0f);
    double mouseSensM = settings::get("camera.sensitivity.mouselook", 20.0f);
    double value = input.getMouseDelta().x * mouseSensH;
    m_mousex += carryDouble(carry_mousex, value);
    if (settings::get("game.freeaim", false)) {
        value = mouseSensM * input.getMouseDelta().y;
        // if (dsda_IntConfig(dsda_config_movement_mouseinvert))
        //     mlooky += G_CarryDouble(carry_mousey, value);
        // else
        m_mouseLookY -= carryDouble(carry_mousey, value);
    } else {
        value = mouseSensV * input.getMouseDelta().y / 8;
        m_mousey += carryDouble(carry_vertmouse, value);
    }
}

bool TicCmdBuilder::weaponSelectable(WeaponType weapon) {
    Player& cplayer = m_game->m_players[m_game->m_consolePlayer];
    GameMode gamemode = WadManager::get()->getGameMode();
    Mission gamemission = WadManager::get()->getMission();

    if (m_game->isHeretic()) {
        return weapon != wp_beak && cplayer.weaponowned[weapon];
    } else if (m_game->isHexen()) {
        return weapon < HEXEN_NUMWEAPONS && cplayer.weaponowned[weapon];
    }

    if (gamemode == shareware) {
        if (weapon == wp_plasma || weapon == wp_bfg) return false;
    }

    // Can't select the super shotgun in Doom 1.
    if (weapon == wp_supershotgun && gamemission == Mission::doom) {
        return false;
    }

    // Can't select a weapon if we don't own it.
    if (!cplayer.weaponowned[weapon]) {
        return false;
    }

    // Can't select the fist if we have the chainsaw, unless
    // we also have the berserk pack.
    if ((m_game->hasDemoCompatibility()) && weapon == wp_fist && cplayer.weaponowned[wp_chainsaw] &&
        !cplayer.powers[pw_strength]) {
        return false;
    }

    return true;
}

static const struct {
    WeaponType weapon{};
    WeaponType weapon_num{};
} weapon_order_table[] = {{wp_fist, wp_fist},
                          {wp_chainsaw, wp_fist},
                          {wp_pistol, wp_pistol},
                          {wp_shotgun, wp_shotgun},
                          {wp_supershotgun, wp_shotgun},
                          {wp_chaingun, wp_chaingun},
                          {wp_missile, wp_missile},
                          {wp_plasma, wp_plasma},
                          {wp_bfg, wp_bfg}};

WeaponType TicCmdBuilder::nextWeapon(int direction) {
    Player& cplayer = m_game->m_players[m_game->m_consolePlayer];
    WeaponType weapon{};

    // Find index in the table.
    if (cplayer.pendingweapon == wp_nochange) {
        weapon = cplayer.readyweapon;
    } else {
        weapon = cplayer.pendingweapon;
    }

    int arrlen = sizeof(weapon_order_table) / sizeof(*weapon_order_table);
    int i = 0;
    for (; i < arrlen; i++) {
        if (weapon_order_table[i].weapon == weapon) {
            break;
        }
    }

    // Switch weapon. Don't loop forever.
    int start_i = i;
    do {
        i += direction;
        i = (i + arrlen) % arrlen;
    } while (i != start_i && !weaponSelectable(weapon_order_table[i].weapon));

    return weapon_order_table[i].weapon_num;
}

}