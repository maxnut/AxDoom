#include "mobj.hpp"
#include "cast.hpp"
#include "doom/game.hpp"
#include "doom/info.hpp"
#include "doom/linespecial.hpp"
#include "doom/math.hpp"
#include "doom/play/thinker.hpp"
#include "wad_manager.hpp"
#include <algorithm>
#include <format>
#include <iostream>
#include <memory>
#include <unordered_set>

namespace doom {

int Mobj::getSpawnHealth() const {
    if (type == MT_SKULL || flags & MF_COUNTKILL) {
        int result;
        if (flags & MF_FRIEND) {
            if (m_game->m_skillInfo.friend_health_factor) {
                result = Fixed::mul(info->m_spawnhealth, m_game->m_skillInfo.friend_health_factor);

                return result > 0 ? result : 1;
            }
        } else if (m_game->m_skillInfo.monster_health_factor) {
            result = Fixed::mul(info->m_spawnhealth, m_game->m_skillInfo.monster_health_factor);

            return result > 0 ? result : 1;
        }
    }

    return info->m_spawnhealth;
}

bool Mobj::isAlive() const {
    return (health > 0) && ((flags & (MF_COUNTKILL | MF_CORPSE | MF_RESSURECTED)) == MF_COUNTKILL);
}

bool Mobj::isSentient() const {
    return health > 0 && info->m_seestate;
}

bool Mobj::isTeleportDestination() const {
    return type == MT_TELEPORTMAN || type == m_game->m_zmtTeleportDest2 || type == m_game->m_zmtTeleportDest3;
}

bool Mobj::isMapSpot() const {
    return type == m_game->m_zmtMapspot || type == m_game->m_zmtMapspotGravity;
}

bool Mobj::useTeleportDestinationHeight() const {
    return type == m_game->m_zmtTeleportDest2 || type == m_game->m_zmtTeleportDest3;
}

bool Mobj::isInfightingImmune(Mobj* source) const {
    return m_game->m_mobjInfo[type].m_infighting_group != IG_DEFAULT &&
        m_game->m_mobjInfo[type].m_infighting_group == m_game->m_mobjInfo[source->type].m_infighting_group;
}

bool Mobj::isProjectileImmune(Mobj* source) const {
    return ( // PG_GROUPLESS means no immunity, even to own species
               m_game->m_mobjInfo[type].m_projectile_group != PG_GROUPLESS || this == source) &&
        (( // target type has default behaviour, and things are the same type
             m_game->m_mobjInfo[type].m_projectile_group == PG_DEFAULT && source->type == type) ||
         ( // target type has special behaviour, and things have the same group
             m_game->m_mobjInfo[type].m_projectile_group != PG_DEFAULT &&
             m_game->m_mobjInfo[type].m_projectile_group == m_game->m_mobjInfo[source->type].m_projectile_group));
}

void Mobj::unlinkFromPosition() {
    if (!(flags & MF_NOSECTOR)) {
        std::erase(subsector->sector->m_mobjs, this);
        m_touchingSectors.clear();
        std::erase_if(subsector->sector->m_touchingMobjs, [&](const SecNode& node) { return this == node.m_mobj.get(); });
        subsector = nullptr;
    }

    if (!(flags & MF_NOBLOCKMAP) && m_bmapList) {
        std::erase(*m_bmapList, this);
        m_bmapList = nullptr;
    }
}

void Mobj::linkFromPosition() {
    Subsector* ss = subsector = m_game->pointInSubsector(x, y);

    if (!ss) {
        std::cout << std::format("Mobj can't find subsector! {} {}\n", x.toFloat(), y.toFloat());
        m_game->pointInSubsector(x, y);
        markForDeletion();
        return;
    }
    if (!(flags & MF_NOSECTOR)) {
        ss->sector->m_mobjs.push_back(this);

        m_game->m_map.createSecnodeList(this, x, y);
    }

    if (!(flags & MF_NOBLOCKMAP)) {
        auto& bmap = m_game->m_map.m_blockmap;
        int blockx = m_game->m_map.getSafeBlockX(x - bmap.m_xOrigin);
        int blocky = m_game->m_map.getSafeBlockY(y - bmap.m_yOrigin);
        if (blockx >= 0 && blockx < bmap.m_columns && blocky >= 0 && blocky < bmap.m_rows) {
            m_bmapList = &bmap.m_mobjs[blocky * bmap.m_columns + blockx];
            m_bmapList->push_back(this);
        }
    }
}

bool Mobj::setState(Statenum state) {
    std::unordered_set<Statenum> visited;

    while (true) {
        if (state == m_game->m_nullState) {
            this->state = nullptr;
            m_game->m_playManager.removeMobj(ref(this));
            return false;
        }

        if (visited.contains(state)) {
            return true;
        }

        auto& st = m_game->m_states[state];
        this->state = &st;
        tics = st.m_tics;
        spritenum = st.m_sprite;
        frame = st.m_frame;

        if (st.m_action.mobjFn) {
            st.m_action.mobjFn(*this);
        }

        if (st.m_tics != 0) {
            return true;
        }

        visited.insert(state);

        state = st.m_nextState;
    }

    return true;
}

void Mobj::kill(Mobj* source) {
    flags &= ~(MF_SHOOTABLE | MF_FLOAT | MF_SKULLFLY);

    if (type != MT_SKULL)
        flags &= ~MF_NOGRAVITY;

    flags |= MF_CORPSE | MF_DROPOFF;
    height.m_value >>= 2;

    // heretic
    flags2 &= ~MF2_PASSMOBJ;

    if (m_game->isMBF21() ||
        (m_game->m_compLevel == mbf_compatibility && !m_game->m_prboomComp[PC_MBF_REMOVE_THINKER_IN_KILLMOBJ].state)) {
        // killough 8/29/98: remove from threaded list
        m_game->m_playManager.updateThinkerClass(shared_from_this());
    }

    if (!((flags ^ MF_COUNTKILL) & (MF_FRIEND | MF_COUNTKILL)))
        m_game->m_totalLive--;

    // dsda_WatchDeath(this);

    // if (m_game->m_mapFormat->hexen && special)
    // {
    //     if (!m_game->isHexen() || (flags & MF_COUNTKILL || type == HEXEN_MT_ZBELL))
    //     {                           // Initiate monster death actions
    //         if (m_game->isHexen() && type == HEXEN_MT_SORCBOSS)
    //         {
    //             byte dummyArgs[3] = {0, 0, 0};
    //             P_StartACS(special, 0, dummyArgs, this, NULL, 0);
    //         }
    //         else
    //         {
    //             m_game->m_mapFormat.execute_line_special(
    //             special, special_args, NULL, 0,
    //             map_info.flags & MI_ACTIVATE_OWN_DEATH_SPECIALS ? this : source
    //             );
    //         }
    //     }
    // }

    Player* sourcePlayer = source ? dyn_cast<Player>(source) : nullptr;
    if (sourcePlayer) {
        // count for intermission
        // if (flags & MF_COUNTKILL) {
        //     dsda_WatchKill(source->player, this);
        // }
        if (auto player = dyn_cast<Player>(this)) {
            sourcePlayer->frags[m_game->getPlayerID(player)]++;

            // if (m_game->isHeretic() && this != source)
            // {
            //     if (sourcePlayer == m_game->m_playerInfo[m_game->m_consolePlayer].m_player)
            //     {
            //         S_StartVoidSound(heretic_sfx_gfrag);
            //     }
            //     if (source->player->chickenTics)
            //     {               // Make a super chicken
            //         P_GivePower(source->player, pw_weaponlevel2);
            //     }
            // }
        }
    }
    // else if (flags & MF_COUNTKILL) { /* Add to kills tally */
    //     if ((m_game->m_compLevel < lxdoom_1_compatibility) || !m_game->m_netGame) {
    //         if (!m_game->m_netGame) {
    //             dsda_WatchKill(&players[0], target);
    //         }
    //         else if (!m_game->m_deathmatch) {
    //             if (lastenemy && lastenemy->health > 0) {
    //                 if(auto lastPlayer = dyn_cast<Player>(lastenemy.get()))
    //                 dsda_WatchKill(lastPlayer, target);
    //             }
    //             else {
    //                 for (auto& info : m_game->m_playerInfo) {
    //                     if (info.m_inGame) {
    //                         dsda_WatchKill(info.m_player, target);
    //                         break;
    //                     }
    //                 }
    //             }
    //         }
    //     }
    //     else if (!deathmatch) {
    //         // try and find a player to give the kill to, otherwise give the
    //         // kill to a random player.  this fixes the missing monsters bug
    //         // in coop - rain
    //         // CPhipps - not a bug as such, but certainly an inconsistency.
    //         if (target->lastenemy && target->lastenemy->health > 0 && target->lastenemy->player) { // Fighting a player
    //             dsda_WatchKill(target->lastenemy->player, target);
    //         }
    //         else {
    //             // cph - randomely choose a player in the game to be credited
    //             //  and do it uniformly between the active players
    //             unsigned int activeplayers = 0, player, i;

    //             for (player = 0; player < g_maxplayers; player++)
    //             if (playeringame[player])
    //                 activeplayers++;

    //             if (activeplayers) {
    //             player = P_Random(pr_friends) % activeplayers;

    //             for (i = 0; i < g_maxplayers; i++)
    //                 if (playeringame[i] && !player--) {
    //                     dsda_WatchKill(&players[i], target);
    //                 }
    //             }
    //         }
    //     }
    // }

    if (m_game->isHexen()) {
        if (flags2 & MF2_FIREDAMAGE) {
            if (type == HEXEN_MT_FIGHTER_BOSS || type == HEXEN_MT_CLERIC_BOSS || type == HEXEN_MT_MAGE_BOSS) {
                switch (type) {
                case HEXEN_MT_FIGHTER_BOSS:
                    // S_StartMobjSound(target, hexen_sfx_player_fighter_burn_death);
                    setState(HEXEN_S_PLAY_F_FDTH1);
                    return;
                case HEXEN_MT_CLERIC_BOSS:
                    // S_StartMobjSound(target, hexen_sfx_player_cleric_burn_death);
                    setState(HEXEN_S_PLAY_C_FDTH1);
                    return;
                case HEXEN_MT_MAGE_BOSS:
                    // S_StartMobjSound(target, hexen_sfx_player_mage_burn_death);
                    setState(HEXEN_S_PLAY_M_FDTH1);
                    return;
                default:
                    break;
                }
            } else if (type == HEXEN_MT_TREEDESTRUCTIBLE) {
                setState(HEXEN_S_ZTREEDES_X1);
                height = 24 * FRACUNIT;
                // S_StartMobjSound(target, hexen_sfx_tree_explode);
                return;
            }
        }

        if (flags2 & MF2_ICEDAMAGE) {
            flags |= MF_ICECORPSE;
            switch (type) {
            case HEXEN_MT_BISHOP:
                setState(HEXEN_S_BISHOP_ICE);
                return;
            case HEXEN_MT_CENTAUR:
            case HEXEN_MT_CENTAURLEADER:
                setState(HEXEN_S_CENTAUR_ICE);
                return;
            case HEXEN_MT_DEMON:
            case HEXEN_MT_DEMON2:
                setState(HEXEN_S_DEMON_ICE);
                return;
            case HEXEN_MT_SERPENT:
            case HEXEN_MT_SERPENTLEADER:
                setState(HEXEN_S_SERPENT_ICE);
                return;
            case HEXEN_MT_WRAITH:
            case HEXEN_MT_WRAITHB:
                setState(HEXEN_S_WRAITH_ICE);
                return;
            case HEXEN_MT_ETTIN:
                setState(HEXEN_S_ETTIN_ICE1);
                return;
            case HEXEN_MT_FIREDEMON:
                setState(HEXEN_S_FIRED_ICE1);
                return;
            case HEXEN_MT_FIGHTER_BOSS:
                setState(HEXEN_S_FIGHTER_ICE);
                return;
            case HEXEN_MT_CLERIC_BOSS:
                setState(HEXEN_S_CLERIC_ICE);
                return;
            case HEXEN_MT_MAGE_BOSS:
                setState(HEXEN_S_MAGE_ICE);
                return;
            case HEXEN_MT_PIG:
                setState(HEXEN_S_PIG_ICE);
                return;
            default:
                flags &= ~MF_ICECORPSE;
                break;
            }
        }

        /*if (type == HEXEN_MT_MINOTAUR) {
            Mobj* master = special1.m;
            if (master->health > 0) {
                if (!ActiveMinotaur(master->player)) {
                    master->player->powers[pw_minotaur] = 0;
                }
            }
        }
        else */
        if (type == HEXEN_MT_TREEDESTRUCTIBLE) {
            height = 24 * FRACUNIT;
        }

        if (health < -(getSpawnHealth() >> 1) && info->m_xdeathstate) {
            // Extreme death
            setState((Statenum)info->m_xdeathstate);
        } else {
            // Normal death
            if ((type == HEXEN_MT_FIREDEMON) && (z <= floorz + 2 * FRACUNIT) && (info->m_xdeathstate)) {
                // This is to fix the imps' staying in fall state
                setState((Statenum)info->m_xdeathstate);
            } else {
                setState((Statenum)info->m_deathstate);
            }
        }
    } else {
        int xdeath_limit = m_game->isHeretic() ? (getSpawnHealth() >> 1) : getSpawnHealth();
        if (health < -xdeath_limit && info->m_xdeathstate)
            setState((Statenum)info->m_xdeathstate);
        else
            setState((Statenum)info->m_deathstate);
    }

    tics -= m_game->m_rng.random(pr_killtics) & 3;

    if (m_game->isRaven())
        return;

    if (tics < 1)
        tics = 1;

    // In Chex Quest, monsters don't drop items.
    if (m_game->m_mission == Mission::tc_chex) {
        return;
    }

    // Drop stuff.
    // This determines the kind of object spawned
    // during the death frame of a thing.

    if (info->m_droppeditem == MT_NULL)
        return;

    auto mo = m_game->m_playManager.spawnMobj<Mobj>(x, y, ONFLOORZ, info->m_droppeditem);
    mo->flags |= MF_DROPPED; // special versions of items

    if (momx == 0 && momy == 0) {
        flags |= MF_FOREGROUND;
    }
}

void Mobj::dealDamage(Mobj* inflictor, Mobj* source, int damage) {
    /* killough 8/31/98: allow bouncers to take damage */
    if (!(flags & (MF_SHOOTABLE | MF_BOUNCES)))
        return; // shouldn't happen...

    if (health <= 0) {
        // hexen
        if (inflictor && inflictor->flags2 & MF2_ICEDAMAGE) {
            return;
        } else if (flags & MF_ICECORPSE) { // frozen
            tics = 1;
            momx = momy = 0;
        }
        return;
    }

    Player* player = dyn_cast<Player>(this);
    Player* sourcePlayer = source ? dyn_cast<Player>(source) : nullptr;

    // hexen has a different order of checks
    if (m_game->isHexen()) {
        if ((flags2 & MF2_INVULNERABLE) && damage < 10000) { // mobj is invulnerable
            if (player)
                return; // for player, no exceptions
            if (inflictor) {
                switch (inflictor->type) {
                    // These inflictors aren't foiled by invulnerability
                case HEXEN_MT_HOLY_FX:
                case HEXEN_MT_POISONCLOUD:
                case HEXEN_MT_FIREBOMB:
                    break;
                default:
                    return;
                }
            } else {
                return;
            }
        }
        if (player) {
            if (damage < 1000 && ((player->cheats & CF_GODMODE) || player->powers[pw_invulnerability])) {
                return;
            }
        }
    }

    if (flags & MF_SKULLFLY) {
        if (m_game->isHeretic() && type == HERETIC_MT_MINOTAUR)
            return;
        momx = momy = momz = 0;
    }

    if (flags2 & MF2_DORMANT) {
        // Invulnerable, and won't wake up
        return;
    }

    if (player && m_game->m_skillInfo.damage_factor) {
        damage = Fixed::mul(damage, m_game->m_skillInfo.damage_factor);
    }

    // Special damage types
    // if (m_game->isRaven() && inflictor) {
    //     switch (inflictor->type)
    //     {
    //     case HERETIC_MT_EGGFX:
    //         if (player)
    //         {
    //         P_ChickenMorphPlayer(player);
    //         }
    //         else
    //         {
    //         P_ChickenMorph(target);
    //         }
    //         return;         // Always return
    //     case HERETIC_MT_WHIRLWIND:
    //         P_TouchWhirlwind(target);
    //         return;
    //     case HERETIC_MT_MINOTAUR:
    //         if (inflictor->flags & MF_SKULLFLY)
    //         {               // Slam only when in charge mode
    //         P_MinotaurSlam(inflictor, target);
    //         return;
    //         }
    //         break;
    //     case HERETIC_MT_MACEFX4:   // Death ball
    //         if ((flags2 & MF2_BOSS) || type == HERETIC_MT_HEAD)
    //         {               // Don't allow cheap boss kills
    //         break;
    //         }
    //         else if (player)
    //         {               // Player specific checks
    //         if (player->powers[pw_invulnerability])
    //         {           // Can't hurt invulnerable players
    //             break;
    //         }
    //         if (P_AutoUseChaosDevice(player))
    //         {           // Player was saved using chaos device
    //             return;
    //         }
    //         }
    //         damage = 10000; // Something's gonna die
    //         break;
    //     case HERETIC_MT_PHOENIXFX2:        // Flame thrower
    //         if (player && P_Random(pr_heretic) < 128)
    //         {               // Freeze player for a bit
    //         reactiontime += 4;
    //         }
    //         break;
    //     case HERETIC_MT_RAINPLR1:  // Rain missiles
    //     case HERETIC_MT_RAINPLR2:
    //     case HERETIC_MT_RAINPLR3:
    //     case HERETIC_MT_RAINPLR4:
    //         if (flags2 & MF2_BOSS)
    //         {               // Decrease damage for bosses
    //         damage = (P_Random(pr_heretic) & 7) + 1;
    //         }
    //         break;
    //     case HERETIC_MT_HORNRODFX2:
    //     case HERETIC_MT_PHOENIXFX1:
    //         if (type == HERETIC_MT_SORCERER2 && P_Random(pr_heretic) < 96)
    //         {               // D'Sparil teleports away
    //         P_DSparilTeleport(target);
    //         return;
    //         }
    //         break;
    //     case HERETIC_MT_BLASTERFX1:
    //     case HERETIC_MT_RIPPER:
    //         if (type == HERETIC_MT_HEAD)
    //         {               // Less damage to Ironlich bosses
    //         damage = P_Random(pr_heretic) & 1;
    //         if (!damage)
    //         {
    //             return;
    //         }
    //         }
    //         break;
    //     case HEXEN_MT_EGGFX:
    //         if (player)
    //         {
    //         P_MorphPlayer(player);
    //         }
    //         else
    //         {
    //         P_MorphMonster(target);
    //         }
    //         return;         // Always return
    //     case HEXEN_MT_TELOTHER_FX1:
    //     case HEXEN_MT_TELOTHER_FX2:
    //     case HEXEN_MT_TELOTHER_FX3:
    //     case HEXEN_MT_TELOTHER_FX4:
    //     case HEXEN_MT_TELOTHER_FX5:
    //         if ((flags & MF_COUNTKILL) &&
    //             (type != HEXEN_MT_SERPENT) &&
    //             (type != HEXEN_MT_SERPENTLEADER) &&
    //             (!(flags2 & MF2_BOSS)))
    //         {
    //         P_TeleportOther(target);
    //         }
    //         return;
    //     case HEXEN_MT_MINOTAUR:
    //         if (inflictor->flags & MF_SKULLFLY)
    //         {               // Slam only when in charge mode
    //         P_MinotaurSlam(inflictor, target);
    //         return;
    //         }
    //         break;
    //     case HEXEN_MT_BISH_FX:
    //         // Bishops are just too nasty
    //         damage >>= 1;
    //         break;
    //     case HEXEN_MT_SHARDFX1:
    //         switch (inflictor->special2.i)
    //         {
    //         case 3:
    //             damage <<= 3;
    //             break;
    //         case 2:
    //             damage <<= 2;
    //             break;
    //         case 1:
    //             damage <<= 1;
    //             break;
    //         default:
    //             break;
    //         }
    //         break;
    //     case HEXEN_MT_CSTAFF_MISSILE:
    //         // Cleric Serpent Staff does poison damage
    //         if (player)
    //         {
    //         P_PoisonPlayer(player, source, 20);
    //         damage >>= 1;
    //         }
    //         break;
    //     case HEXEN_MT_ICEGUY_FX2:
    //         damage >>= 1;
    //         break;
    //     case HEXEN_MT_POISONDART:
    //         if (player)
    //         {
    //         P_PoisonPlayer(player, source, 20);
    //         damage >>= 1;
    //         }
    //         break;
    //     case HEXEN_MT_POISONCLOUD:
    //         if (player)
    //         {
    //         if (player->poisoncount < 4)
    //         {
    //             P_PoisonDamage(player, source, 15 + (P_Random(pr_hexen) & 15), false);  // Don't play painsound
    //             P_PoisonPlayer(player, source, 50);
    //             S_StartMobjSound(target, hexen_sfx_player_poisoncough);
    //         }
    //         return;
    //         }
    //         else if (!(flags & MF_COUNTKILL))
    //         {               // only damage monsters/players with the poison cloud
    //         return;
    //         }
    //         break;
    //     case HEXEN_MT_FSWORD_MISSILE:
    //         if (player)
    //         {
    //         damage -= damage >> 2;
    //         }
    //         break;
    //     default:
    //         break;
    //     }
    // }

    // Some close combat weapons should not
    // inflict thrust and push the victim out of reach,
    // thus kick away unless using the chainsaw.

    if (inflictor && !(flags & MF_NOCLIP) && // hexen_note: not done in hexen, does it matter?
        !(source && sourcePlayer &&
          (m_game->isHexen() || m_game->m_weaponInfo[sourcePlayer->readyweapon].flags & WPF_NOTHRUST)) &&
        !(inflictor->flags2 & MF2_NODMGTHRUST)) {
        unsigned ang = m_game->pointToAngle2(inflictor->x, inflictor->y, x, y);

        Fixed thrust = damage * (FRACUNIT >> 3) * m_game->m_thrustFactor / info->m_mass;

        // make fall forwards sometimes
        if (damage < 40 && damage > health && z - inflictor->z > 64 * FRACUNIT &&
            m_game->m_rng.random(pr_damagemobj) & 1) {
            ang += ANG180;
            thrust.m_value *= 4;
        }

        ang >>= ANGLETOFINESHIFT;

        if (source && sourcePlayer && (source == inflictor) && sourcePlayer->powers[pw_weaponlevel2] &&
            sourcePlayer->readyweapon == wp_staff) {
            // Staff power level 2
            momx += Fixed::mul(10 * FRACUNIT, m_game->m_fineCosine[ang]);
            momy += Fixed::mul(10 * FRACUNIT, m_game->m_fineSine[ang]);
            if (!(flags & MF_NOGRAVITY)) {
                momz += 5 * FRACUNIT;
            }
        } else {
            momx += Fixed::mul(thrust, m_game->m_fineCosine[ang]);
            momy += Fixed::mul(thrust, m_game->m_fineSine[ang]);
        }

        /* killough 11/98: thrust objects hanging off ledges */
        if (intflags & MIF_FALLING && gear >= MAXGEAR)
            gear = 0;
    }

    if (player) {
        player->dealDamagePlayer(inflictor, source, damage);
    }

    // dsda_WatchDamage(target, inflictor, source, damage);

    // do the damage
    health -= damage;
    if (health <= 0) {
        if (m_game->isHeretic()) {
            special1.i = damage;
            if (type == HERETIC_MT_POD && source && source->type != HERETIC_MT_POD) {
                // Make sure players get frags for chain-reaction kills
                target = Mobj::ref(source);
            }
            if (player && inflictor && !player->chickenTics) {
                // Check for flame death
                if ((inflictor->flags2 & MF2_FIREDAMAGE) ||
                    ((inflictor->type == HERETIC_MT_PHOENIXFX1) && (health > -50) && (damage > 25))) {
                    flags2 |= MF2_FIREDAMAGE;
                }
            }
        } else if (m_game->isHexen()) {
            if (inflictor) {
                // check for special fire damage or ice damage deaths
                if (inflictor->flags2 & MF2_FIREDAMAGE) {
                    if (player && !player->morphTics) {
                        // Check for flame death
                        if (health > -50 && damage > 25) {
                            flags2 |= MF2_FIREDAMAGE;
                        }
                    } else {
                        flags2 |= MF2_FIREDAMAGE;
                    }
                } else if (inflictor->flags2 & MF2_ICEDAMAGE) {
                    flags2 |= MF2_ICEDAMAGE;
                }
            }
            if (source && (source->type == HEXEN_MT_MINOTAUR)) {
                // Minotaur's kills go to his master
                auto& master = source->special1.m;
                if (auto masterPlayer = dyn_cast<Player>(master)) {
                    source = master.get();
                }
            }
            if (sourcePlayer && (sourcePlayer->readyweapon == wp_fourth)) {
                // Always extreme death from fourth weapon
                health = -5000;
            }
        }

        kill(source);
        return;
    }

    // killough 9/7/98: keep track of targets so that friends can help friends
    if (m_game->hasMBFFeatures()) {
        /* If target is a player, set player's target to source,
        * so that a friend can tell who's hurting a player
        */
        if (player) {
            target = Mobj::ref(source);
        }

        /* killough 9/8/98:
        * If target's health is less than 50%, move it to the front of its list.
        * This will slightly increase the chances that enemies will choose to
        * "finish it off", but its main purpose is to alert friends of danger.
        */
        if (health * 2 < getSpawnHealth()) {
            auto& container = m_game->m_playManager.m_thinkers[flags & MF_FRIEND ? th_friends : th_enemies];
            auto it = std::find(container.begin(), container.end(), shared_from_this());

            container.push_back(*it);
            container.erase(it);
        }
    }

    bool justhit = false;

    if (!(m_game->m_skillInfo.flags & SI_NO_PAIN) && m_game->m_rng.random(pr_painchance) < info->m_painchance &&
        !(flags & MF_SKULLFLY)) { //killough 11/98: see below
        if (m_game->isHexen() && inflictor && inflictor->type >= HEXEN_MT_LIGHTNING_FLOOR &&
            inflictor->type <= HEXEN_MT_LIGHTNING_ZAP) {
            if (m_game->m_rng.random(pr_hexen) < 96) {
                flags |= MF_JUSTHIT; // fight back!
                setState((Statenum)info->m_painstate);
            } else {
                // "electrocute" the target
                frame |= FF_FULLBRIGHT;
                m_game->m_rng.random(pr_hexen);
                // if (flags & MF_COUNTKILL && m_game->m_rng.random(pr_hexen) < 128
                //     && !S_GetSoundPlayingInfo(target, hexen_sfx_puppybeat)) {
                //     if ((type == HEXEN_MT_CENTAUR) ||
                //         (type == HEXEN_MT_CENTAURLEADER) ||
                //         (type == HEXEN_MT_ETTIN)) {
                //         S_StartMobjSound(target, hexen_sfx_puppybeat);
                //     }
                // }
            }
        } else {
            if (m_game->hasMBFFeatures())
                justhit = true;
            else
                flags |= MF_JUSTHIT; // fight back!

            setState((Statenum)info->m_painstate);
            m_game->m_rng.random(pr_hexen);
            // if (m_game->isHexen() && inflictor && inflictor->type == HEXEN_MT_POISONCLOUD) {
            //     if (flags & MF_COUNTKILL && P_Random(pr_hexen) < 128
            //         && !S_GetSoundPlayingInfo(target, hexen_sfx_puppybeat))
            //     {
            //         if ((type == HEXEN_MT_CENTAUR) ||
            //             (type == HEXEN_MT_CENTAURLEADER) ||
            //             (type == HEXEN_MT_ETTIN))
            //         {
            //             S_StartMobjSound(target, hexen_sfx_puppybeat);
            //         }
            //     }
            // }
        }
    }

    reactiontime = 0; // we're awake now...

    /* killough 9/9/98: cleaned up, made more consistent: */
    //e6y: Monsters could commit suicide in Doom v1.2 if they damaged themselves by exploding a barrel
    if (source && (source != this || m_game->m_compLevel == doom_12_compatibility) &&
        !(source->flags2 & MF2_DMGIGNORED) && (!threshold || flags2 & MF2_NOTHRESHOLD) &&
        ((source->flags ^ flags) & MF_FRIEND || m_game->m_monsterInfighting || !m_game->hasMBFFeatures()) &&
        !(m_game->isRaven() &&
          (source->flags2 & MF2_BOSS || (type == HERETIC_MT_SORCERER2 && source->type == HERETIC_MT_WIZARD) ||
           type == HEXEN_MT_BISHOP || type == HEXEN_MT_MINOTAUR ||
           (type == HEXEN_MT_CENTAUR && source->type == HEXEN_MT_CENTAURLEADER) ||
           (type == HEXEN_MT_CENTAURLEADER && source->type == HEXEN_MT_CENTAUR))) &&
        !isInfightingImmune(source)) {
        /* if not intent on another player, chase after this one
        *
        * killough 2/15/98: remember last enemy, to prevent
        * sleeping early; 2/21/98: Place priority on players
        * killough 9/9/98: cleaned up, made more consistent:
        */

        Player* lastEnemyPlayer = dyn_cast<Player>(lastenemy.get());

        if (!lastenemy || lastenemy->health <= 0 ||
            (!m_game->hasMBFFeatures() ? !lastEnemyPlayer
                                       : !((flags ^ lastenemy->flags) & MF_FRIEND) &&
                     target.get() != source)) { // remember last enemy - killough
            lastenemy = target;
        }

        target = Mobj::ref(source); // killough 11/98
        threshold = BASETHRESHOLD;
        if (state == &m_game->m_states[info->m_spawnstate] && info->m_seestate != m_game->m_nullState) {
            setState((Statenum)info->m_seestate);
        }
    }

    /* killough 11/98: Don't attack a friend, unless hit by that friend.
    * cph 2006/04/01 - implicitly this is only if mbf_features */
    if (!m_game->hasDemoCompatibility() && justhit &&
        (target.get() == source || !target || !(flags & flags & MF_FRIEND))) {
        flags |= MF_JUSTHIT; // fight back!
    }
}

int Mobj::getFriction(int* frictionFactor) {
    int friction = ORIG_FRICTION;
    int movefactor = ORIG_FRICTION_FACTOR;

    /* Assign the friction value to objects on the floor, non-floating,
    * and clipped. Normally the object's friction value is kept at
    * ORIG_FRICTION and this thinker changes it for icy or muddy floors.
    *
    * When the object is straddling sectors with the same
    * floorheight that have different frictions, use the lowest
    * friction value (muddy has precedence over icy).
    */

    Player* player = dyn_cast<Player>(this);

    if (flags & MF_FLY) {
        friction = FRICTION_FLY;
    } else {
        if (!(flags & (MF_NOCLIP | MF_NOGRAVITY)) &&
            (m_game->hasMBFFeatures() || (player && !m_game->hasCompatibility())) && m_game->m_variableFriction) {
            for (Sector* sec : m_touchingSectors) {
                if (sec->flags & SECF_FRICTION && (sec->friction < friction || friction == ORIG_FRICTION) &&
                    (z <= sec->floorheight ||
                     (sec->heightsec != -1 && z <= m_game->m_map.m_sectors[sec->heightsec].floorheight &&
                      m_game->hasMBFFeatures()))) {
                    friction = sec->friction;
                    movefactor = sec->movefactor;
                }
            }
        }
    }

    if (frictionFactor) {
        *frictionFactor = movefactor;
    }

    return friction;
}

void Mobj::XYMovement() {
    Player* player = nullptr;
    Map& map = m_game->m_map;

    Fixed xmove, ymove;
    //e6y
    Fixed oldx, oldy; // phares 9/10/98: reducing bobbing/momentum on ice

    // heretic
    int special;

    if (!(momx | momy)) // Any momentum?
    {
        if (flags & MF_SKULLFLY) {
            Statenum new_state;
            // the skull slammed into something

            flags &= ~MF_SKULLFLY;
            momz = 0;

            if (m_game->isRaven())
                new_state = (Statenum)info->m_seestate;
            else
                new_state = (Statenum)info->m_spawnstate;

            setState(new_state);
        }
        return;
    }

    special = subsector->sector->special;
    // TODO apply sector movement special
    m_game->m_mapFormat->applySectorMovementSpecial(this, special);

    player = dyn_cast<Player>(this);
    int playerId = player ? m_game->getPlayerID(player) : -1;

    if (momx > MAXMOVE)
        momx = MAXMOVE;
    else if (momx < -MAXMOVE)
        momx = -MAXMOVE;

    if (momy > MAXMOVE)
        momy = MAXMOVE;
    else if (momy < -MAXMOVE)
        momy = -MAXMOVE;

    xmove = momx;
    ymove = momy;

    oldx = x; // phares 9/10/98: new code to reduce bobbing/momentum
    oldy = y; // when on ice & up against wall. These will be compared
    // to your x,y values later to see if you were able to move

    do {
        Fixed ptryx, ptryy;
        Angle angle;

        // killough 8/9/98: fix bug in original Doom source:
        // Large negative displacements were never considered.
        // This explains the tendency for Mancubus fireballs
        // to pass through walls.
        // CPhipps - compatibility optioned

        if (xmove > MAXMOVE / 2 || ymove > MAXMOVE / 2 ||
            (!m_game->m_comp[comp_moveblock] && (xmove < -MAXMOVE / 2 || ymove < -MAXMOVE / 2))) {
            ptryx = x + xmove / 2;
            ptryy = y + ymove / 2;
            xmove.m_value >>= 1;
            ymove.m_value >>= 1;
        } else {
            ptryx = x + xmove;
            ptryy = y + ymove;
            xmove = ymove = 0;
        }

        // killough 3/15/98: Allow objects to drop off

        if (!map.tryMove(this, ptryx, ptryy, true)) {
            // blocked move

            // killough 8/11/98: bouncing off walls
            // killough 10/98:
            // Add ability for objects other than players to bounce on ice

            if (!(flags & MF_MISSILE) && m_game->hasMBFFeatures() &&
                (flags & MF_BOUNCES ||
                 (!player && map.m_blockLine && m_game->m_variableFriction && z <= floorz &&
                  getFriction(nullptr) > ORIG_FRICTION))) {
                if (map.m_blockLine) {
                    Fixed r = ((map.m_blockLine->dx >> FRACBITS) * momx + (map.m_blockLine->dy >> FRACBITS) * momy) /
                        ((map.m_blockLine->dx >> FRACBITS) * (map.m_blockLine->dx >> FRACBITS) +
                         (map.m_blockLine->dy >> FRACBITS) * (map.m_blockLine->dy >> FRACBITS));
                    Fixed x = Fixed::mul(r, map.m_blockLine->dx);
                    Fixed y = Fixed::mul(r, map.m_blockLine->dy);

                    // reflect momentum away from wall

                    momx = x * 2 - momx;
                    momy = y * 2 - momy;

                    // if under gravity, slow down in
                    // direction perpendicular to wall.

                    if (!(flags & MF_NOGRAVITY)) {
                        momx = (momx + x) / 2;
                        momy = (momy + y) / 2;
                    }
                } else {
                    momx = momy = 0;
                }
            } else if (player || flags2 & MF2_SLIDE) { // try to slide along it
                if (map.m_blockingMobj == nullptr || m_game->m_mapFormat->zdoom) {
                    map.slideMove(this);
                } else {
                    if (map.tryMove(this, x, ptryy, 0)) {
                        momx = 0;
                    } else if (map.tryMove(this, ptryx, y, 0)) {
                        momy = 0;
                    } else {
                        momx = momy = 0;
                    }
                }
            } else if (flags & MF_MISSILE) {
                if (m_game->isHexen() && flags2 & MF2_FLOORBOUNCE) {
                    Player* blockingPlayer = dyn_cast<Player>(map.m_blockingMobj);
                    if (map.m_blockingMobj) {
                        if ((map.m_blockingMobj->flags2 & MF2_REFLECTIVE) ||
                            ((!blockingPlayer) && (!(map.m_blockingMobj->flags & MF_COUNTKILL)))) {
                            Fixed speed;

                            angle = m_game->pointToAngle2(map.m_blockingMobj->x, map.m_blockingMobj->y, x, y) +
                                ANG1 * ((m_game->m_rng.random(pr_hexen) % 16) - 8);
                            speed = approxDistance(momx, momy);
                            speed = Fixed::mul(speed, 0.75 * FRACUNIT);
                            angle = angle;
                            angle.m_value >>= ANGLETOFINESHIFT;
                            momx = Fixed::mul(speed, m_game->m_fineCosine[angle]);
                            momy = Fixed::mul(speed, m_game->m_fineSine[angle]);
                            // TODO start mobj sound
                            // if (info->m_seesound)
                            // {
                            //     S_StartMobjSound(mo, info->m_seesound);
                            // }
                            return;
                        } else { // Struck a player/creature
                            // P_ExplodeMissile(mo); TODO explode missile
                        }
                    } else { // Struck a wall
                        map.bounceWall(this);
                        switch (type) {
                        case HEXEN_MT_SORCBALL1:
                        case HEXEN_MT_SORCBALL2:
                        case HEXEN_MT_SORCBALL3:
                        case HEXEN_MT_SORCFX1:
                            break;
                        default:
                            // TODO start mobj sound
                            // if (info->m_seesound) {
                            // S_StartMobjSound(mo, info->seesound);
                            // }
                            break;
                        }
                        return;
                    }
                }

                if (map.m_blockingMobj && (map.m_blockingMobj->flags2 & MF2_REFLECTIVE)) {
                    angle = m_game->pointToAngle2(map.m_blockingMobj->x, map.m_blockingMobj->y, x, y);

                    // Change angle for delflection/reflection
                    switch (map.m_blockingMobj->type) {
                    case HEXEN_MT_CENTAUR:
                    case HEXEN_MT_CENTAURLEADER:
                        if (abs((int)angle - (int)map.m_blockingMobj->angle) >> 24 > 45)
                            goto explode;
                        if (type == HEXEN_MT_HOLY_FX)
                            goto explode;
                        // Drop through to sorcerer full reflection
                    case HEXEN_MT_SORCBOSS:
                        // Deflection
                        if (m_game->m_rng.random(pr_hexen) < 128) {
                            angle.m_value += ANG45;
                        } else {
                            angle.m_value -= ANG45;
                        }
                        break;
                    default:
                        // Reflection
                        angle.m_value += ANG1 * ((m_game->m_rng.random(pr_hexen) % 16) - 8);
                        break;
                    }

                    // Reflect the missile along angle
                    angle = angle;
                    angle.m_value >>= ANGLETOFINESHIFT;
                    momx = Fixed::mul(info->m_speed >> 1, m_game->m_fineCosine[angle]);
                    momy = Fixed::mul(info->m_speed >> 1, m_game->m_fineSine[angle]);
                    if (flags2 & MF2_SEEKERMISSILE) {
                        special1.m = target;
                    }
                    target = Mobj::ref(map.m_blockingMobj);
                    return;
                }

            explode:
                // explode a missile
                if (map.m_ceilingLine && map.m_ceilingLine->backsector &&
                    map.m_ceilingLine->backsector->ceilingpic.m_name ==
                        WadManager::get()->getTexture(m_game->m_skyFlatName).m_name) { // TODO probably change this
                    if (m_game->isRaven() && type == m_game->m_mtSkullPop) {
                        momx = momy = 0;
                        momz = -FRACUNIT;
                        return;
                    } else if (m_game->isHexen() && type == HEXEN_MT_HOLY_FX) {
                        // TODO explode missile
                        // P_ExplodeMissile(mo);
                        return;
                    } else if (m_game->hasDemoCompatibility() || // killough
                               z > map.m_ceilingLine->backsector->ceilingheight) {
                        // Hack to prevent missiles exploding
                        // against the sky.
                        // Does not handle sky floors.

                        m_game->m_playManager.removeMobj(ref(this));
                        return;
                    }
                }

                // [RH] Don't explode on horizon lines.
                if (m_game->m_mapFormat->zdoom && map.m_blockLine && map.m_blockLine->special == zl_line_horizon) {
                    m_game->m_playManager.removeMobj(ref(this));
                    return;
                }

                // TODO explode missile
                // P_ExplodeMissile(mo);
            } else { // whatever else it is, it is now standing still in (x,y)
                momx = momy = 0;
            }
        }
    } while (xmove || ymove);

    /* no friction for missiles or skulls ever, no friction when airborne */
    if (flags & (MF_MISSILE | MF_SKULLFLY)) {
        return;
    }

    // TODO mapinfo map info
    // if (
    //     z > floorz && !(flags2 & MF2_ONMOBJ) && !(flags & MF_FLY) &&
    //     player && player && map_info.air_control > 256
    // )
    // {
    //     momx = Fixed::mul(momx, map_info.air_friction);
    //     momy = Fixed::mul(momy, map_info.air_friction);

    //     player->playerMomx = Fixed::mul(player->playerMomx, map_info.air_friction);
    //     player->playerMomy = Fixed::mul(player->playerMomy, map_info.air_friction);
    //     return;
    // }

    if (z > floorz && !(flags & MF_FLY) && !(flags2 & MF2_FLY) && !(flags2 & MF2_ONMOBJ) &&
        (!m_game->isHexen() || type != HEXEN_MT_BLASTEFFECT)) {
        return;
    }

    /* killough 8/11/98: add bouncers
    * killough 9/15/98: add objects falling off ledges
    * killough 11/98: only include bouncers hanging off ledges
    */
    if (((flags & MF_BOUNCES && z > dropoffz) || flags & MF_CORPSE || intflags & MIF_FALLING) &&
        (momx > FRACUNIT / 4 || momx < -FRACUNIT / 4 || momy > FRACUNIT / 4 || momy < -FRACUNIT / 4) &&
        floorz != subsector->sector->floorheight) {
        return; // do not stop sliding if halfway off a step with some momentum
    }

    // killough 11/98:
    // Stop voodoo dolls that have come to rest, despite any
    // moving corresponding player, except in old demos:

    if (momx > -STOPSPEED && momx < STOPSPEED && momy > -STOPSPEED && momy < STOPSPEED &&
        !(m_game->m_mapFormat->zdoom && intflags & MIF_SCROLLING) &&
        (!player || !(player->cmd.forwardmove | player->cmd.sidemove) ||
         (playerId == -1 && m_game->m_compLevel >= lxdoom_1_compatibility &&
          (m_game->m_comp[comp_voodooscroller] || !(intflags & MIF_SCROLLING))))) {
        // if in a walking frame, stop moving

        // killough 10/98:
        // Don't affect main player when voodoo dolls stop, except in old demos:

        if (player) {
            if (player->chickenTics) {
                if ((unsigned)(player->state - m_game->m_states.data() - HERETIC_S_CHICPLAY_RUN1) < 4) {
                    player->setState(HERETIC_S_CHICPLAY);
                }
            }
            // TODO pclass
            // else {
            //     if ((unsigned)(player->state - m_game->m_states.data() - pclass[player->pclass].run_state) < 4)
            //     {
            //     if (m_game->isRaven() || player->mo == mo || compatibility_level >= lxdoom_1_compatibility)
            //     {
            //         P_SetMobjState(player->mo, pclass[player->pclass].normal_state);
            //     }
            //     }
            // }
        }

        momx = momy = 0;

        /* killough 10/98: kill any bobbing momentum too (except in voodoo dolls)
        * cph - DEMOSYNC - needs compatibility check?
        */
        if (!m_game->isRaven() && player && playerId != -1) {
            player->playerMomx = player->playerMomy = 0;
        }
    } else {
        /* phares 3/17/98
        *
        * Friction will have been adjusted by friction thinkers for
        * icy or muddy floors. Otherwise it was never touched and
        * remained set at ORIG_FRICTION
        *
        * killough 8/28/98: removed inefficient thinker algorithm,
        * instead using touching_sectorlist in P_GetFriction() to
        * determine friction (and thus only when it is needed).
        *
        * killough 10/98: changed to work with new bobbing method.
        * Reducing player momentum is no longer needed to reduce
        * bobbing, so ice works much better now.
        *
        * cph - DEMOSYNC - need old code for Boom demos?
        */

        //e6y
        if (m_game->m_compLevel <= boom_201_compatibility && !m_game->m_prboomComp[PC_PRBOOM_FRICTION].state) {
            if (flags2 & MF2_FLY && !(z <= floorz) && !(flags2 & MF2_ONMOBJ)) {
                momx = Fixed::mul(momx, FRICTION_FLY);
                momy = Fixed::mul(momy, FRICTION_FLY);
            } else if (
                // TODO get thing floor type
                // hexen ? P_GetThingFloorType(mo) == FLOOR_ICE :
                // heretic ? special == 15 :
                false) {
                momx = Fixed::mul(momx, FRICTION_LOW);
                momy = Fixed::mul(momy, FRICTION_LOW);
            } else {
                // phares 3/17/98
                // Friction will have been adjusted by friction thinkers for icy
                // or muddy floors. Otherwise it was never touched and
                // remained set at ORIG_FRICTION
                momx = Fixed::mul(momx, friction);
                momy = Fixed::mul(momy, friction);
            }

            friction = ORIG_FRICTION; // reset to normal for next tic
        } else if (m_game->m_compLevel <= lxdoom_1_compatibility && !m_game->m_prboomComp[PC_PRBOOM_FRICTION].state) {
            // phares 9/10/98: reduce bobbing/momentum when on ice & up against wall

            if ((oldx == x) && (oldy == y)) // Did you go anywhere?
            { // No. Use original friction. This allows you to not bob so much
                // if you're on ice, but keeps enough momentum around to break free
                // when you're mildly stuck in a wall.
                momx = Fixed::mul(momx, ORIG_FRICTION);
                momy = Fixed::mul(momy, ORIG_FRICTION);
            } else { // Yes. Use stored friction.
                momx = Fixed::mul(momx, friction);
                momy = Fixed::mul(momy, friction);
            }
            friction = ORIG_FRICTION; // reset to normal for next tic
        } else {
            Fixed friction = getFriction(nullptr);

            momx = Fixed::mul(momx, friction);
            momy = Fixed::mul(momy, friction);

            /* killough 10/98: Always decrease player bobbing by ORIG_FRICTION.
            * This prevents problems with bobbing on ice, where it was not being
            * reduced fast enough, leading to all sorts of kludges being developed.
            */

            if (player && playerId != -1) { /* Not voodoo dolls */
                player->momx = Fixed::mul(player->momx, ORIG_FRICTION);
                player->momy = Fixed::mul(player->momy, ORIG_FRICTION);
            }
        }
    }
}

int Mobj::getFloorType() const {
    // TODO hexen weird stuff
    // if (hexen && thing->floorpic) {
    //     return (TerrainTypes[thing->floorpic]);
    // }
    // else {
    return m_game->getTerrainType(subsector->sector->floorpic.m_name);
    // }
}

int Mobj::hitFloor() {
    if (floorz != subsector->sector->floorheight) { // don't splash if landing on the edge above water/lava/etc....
        return (FLOOR_SOLID);
    }

    // if (hexen) return Hexen_P_HitFloor(thing); TODO hexen

    switch (getFloorType()) {
    case FLOOR_WATER: {
        m_game->m_playManager.spawnMobj(x, y, ONFLOORZ, HERETIC_MT_SPLASHBASE);
        auto mo = m_game->m_playManager.spawnMobj(x, y, ONFLOORZ, HERETIC_MT_SPLASH);
        mo->target = ref(this);
        mo->momx = m_game->m_rng.subRandom() << 8;
        mo->momy = m_game->m_rng.subRandom() << 8;
        mo->momz = 2 * FRACUNIT + (m_game->m_rng.random(pr_heretic) << 8);
        // S_StartMobjSound(mo, heretic_sfx_gloop); TODO sound
        return (FLOOR_WATER);
    }
    case FLOOR_LAVA: {
        m_game->m_playManager.spawnMobj(x, y, ONFLOORZ, HERETIC_MT_LAVASPLASH);
        auto mo = m_game->m_playManager.spawnMobj(x, y, ONFLOORZ, HERETIC_MT_LAVASMOKE);
        mo->momz = FRACUNIT + (m_game->m_rng.random(pr_heretic) << 7);
        // S_StartMobjSound(mo, heretic_sfx_burn); TODO sound
        return (FLOOR_LAVA);
    }
    case FLOOR_SLUDGE: {
        m_game->m_playManager.spawnMobj(x, y, ONFLOORZ, HERETIC_MT_SLUDGESPLASH);
        auto mo = m_game->m_playManager.spawnMobj(x, y, ONFLOORZ, HERETIC_MT_SLUDGECHUNK);
        mo->target = ref(this);
        mo->momx = m_game->m_rng.subRandom() << 8;
        mo->momy = m_game->m_rng.subRandom() << 8;
        mo->momz = FRACUNIT + (m_game->m_rng.random(pr_heretic) << 8);
        return (FLOOR_SLUDGE);
    }
    }
    return (FLOOR_SOLID);
}

void Mobj::floorBounceMissile() {
    if (m_game->isHexen()) {
        if (hitFloor() >= FLOOR_LIQUID) {
            switch (type) {
            case HEXEN_MT_SORCFX1:
            case HEXEN_MT_SORCBALL1:
            case HEXEN_MT_SORCBALL2:
            case HEXEN_MT_SORCBALL3:
                break;
            default:
                m_game->m_playManager.removeMobj(ref(this));
                return;
            }
        }
        switch (type) {
        case HEXEN_MT_SORCFX1:
            momz = -momz; // no energy absorbed
            break;
        case HEXEN_MT_SGSHARD1:
        case HEXEN_MT_SGSHARD2:
        case HEXEN_MT_SGSHARD3:
        case HEXEN_MT_SGSHARD4:
        case HEXEN_MT_SGSHARD5:
        case HEXEN_MT_SGSHARD6:
        case HEXEN_MT_SGSHARD7:
        case HEXEN_MT_SGSHARD8:
        case HEXEN_MT_SGSHARD9:
        case HEXEN_MT_SGSHARD0:
            momz = Fixed::mul(momz, -0.3 * FRACUNIT);
            if (abs(momz) < (FRACUNIT / 2)) {
                setState(HEXEN_S_NULL);
                return;
            }
            break;
        default:
            momz = Fixed::mul(momz, -0.7 * FRACUNIT);
            break;
        }
        momx = 2 * momx / 3;
        momy = 2 * momy / 3;
        if (info->m_seesound) {
            switch (type) {
            case HEXEN_MT_SORCBALL1:
            case HEXEN_MT_SORCBALL2:
            case HEXEN_MT_SORCBALL3:
                // if (!special_args[0])
                //     S_StartMobjSound(mo, info->seesound); TODO sound
                break;
            default:
                // S_StartMobjSound(mo, info->seesound); TODO sound
                break;
            }
            // S_StartMobjSound(mo, info->seesound); TODO sound
        }
    } else {
        momz = -momz;
        setState((Statenum)m_game->m_mobjInfo[type].m_deathstate);
    }
}

Fixed Mobj::getGravity() const {
    return Fixed::mul(subsector->sector->gravity, gravity);
}

void Mobj::ZMovement() {
    Fixed gravity = getGravity();
    auto& map = m_game->m_map;
    Player* player = dyn_cast<Player>(this);
    int playerID = m_game->getPlayerID(player);

    /* killough 7/11/98:
   * BFG fireballs bounced on floors and ceilings in Pre-Beta Doom
   * killough 8/9/98: added support for non-missile objects bouncing
   * (e.g. grenade, mine, pipebomb)
   */

    if (flags & MF_BOUNCES && momz) {
        z += momz;
        if (z <= floorz) /* bounce off floors */
        {
            z = floorz;
            if (momz < 0) {
                momz = -momz;
                if (!(flags & MF_NOGRAVITY)) /* bounce back with decay */
                {
                    momz = flags & MF_FLOAT ? // floaters fall slowly
                        flags & MF_DROPOFF ? // DROPOFF indicates rate
                            Fixed::mul(momz, (Fixed)(FRACUNIT * .85))
                                           : Fixed::mul(momz, (Fixed)(FRACUNIT * .70))
                                            : Fixed::mul(momz, (Fixed)(FRACUNIT * .45));

                    /* Bring it to rest below a certain speed */
                    if (std::abs(momz) <= info->m_mass * (gravity * 4 / 256))
                        momz = 0;
                }

                /* killough 11/98: touchy objects explode on impact */
                if (flags & MF_TOUCHY && intflags & MIF_ARMED && health > 0) {
                    dealDamage(nullptr, nullptr, health);
                } else if (flags & MF_FLOAT && isSentient()) {
                    goto floater;
                }
                return;
            }
        } else if (z >= ceilingz - height) {
            /* bounce off ceilings */
            z = ceilingz - height;
            if (momz > 0) {
                if (subsector->sector->ceilingpic.m_name != m_game->m_skyFlatName)
                    momz = -momz; /* always bounce off non-sky ceiling */
                else if (flags & MF_MISSILE)
                    m_game->m_playManager.removeMobj(ref(this)); /* missiles don't bounce off skies */
                else if (flags & MF_NOGRAVITY)
                    momz = -momz; // bounce unless under gravity

                if (flags & MF_FLOAT && isSentient())
                    goto floater;

                return;
            }
        } else {
            if (!(flags & MF_NOGRAVITY)) /* free-fall under gravity */
                momz -= info->m_mass * (gravity / 256);

            if (flags & MF_FLOAT && isSentient())
                goto floater;
            return;
        }

        /* came to a stop */
        momz = 0;

        if (flags & MF_MISSILE) {
            if (map.m_ceilingLine && map.m_ceilingLine->backsector &&
                map.m_ceilingLine->backsector->ceilingpic.m_name == m_game->m_skyFlatName &&
                z > map.m_ceilingLine->backsector->ceilingheight)
                m_game->m_playManager.removeMobj(ref(this)); /* don't explode on skies */
            // else
            //     P_ExplodeMissile(mo); TODO explode missile
        }

        if (flags & MF_FLOAT && isSentient())
            goto floater;
        return;
    }

    /* killough 8/9/98: end bouncing object code */

    // check for smooth step up

    if (player && //e6y: restoring original visual behaviour for demo_compatibility
        (m_game->hasDemoCompatibility() || playerID != -1) && // killough 5/12/98: exclude voodoo dolls
        z < floorz) {
        player->viewheight -= floorz - z;
        player->deltaviewheight = (m_game->m_viewHeight - player->viewheight) >> 3;
    }

    // adjust altitude

    z += momz;

floater:
    if ((flags & MF_FLOAT) && target)

        // float down towards target if too close

        if (!(flags & MF_SKULLFLY) && !(flags & MF_INFLOAT)) {
            Fixed delta;
            if (approxDistance(x - target->x, y - target->y) < std::abs(delta = target->z + (height >> 1) - z) * 3)
                z += delta < 0 ? -FLOATSPEED : FLOATSPEED;
        }

    if (player && (flags & MF_FLY) && (z > floorz)) {
        z += m_game->m_fineSine[(FINEANGLES / 80 * m_game->m_gameTic) & FINEMASK] / 8;
        momz = Fixed::mul(momz, FRICTION_FLY);
    }

    if (player && flags2 & MF2_FLY && !(z <= floorz) && m_game->m_playManager.m_levelTime & 2) {
        z += m_game->m_fineSine[(FINEANGLES / 20 * m_game->m_playManager.m_levelTime >> 2) & FINEMASK];
    }

    // clip movement

    if (z <= floorz) {
        // hit the floor

        if (m_game->isRaven()) {
            if (flags & MF_MISSILE) {
                z = floorz;
                if (flags2 & MF2_FLOORBOUNCE) {
                    floorBounceMissile();
                    return;
                } else if (m_game->isRaven() &&
                           (type == HERETIC_MT_MNTRFX2 || type == HEXEN_MT_MNTRFX2 ||
                            type == HEXEN_MT_LIGHTNING_FLOOR)) { // Minotaur floor fire can go up steps
                    return;
                } else if (m_game->isHexen() && type == HEXEN_MT_HOLY_FX) { // The spirit struck the ground
                    momz = 0;
                    hitFloor();
                    return;
                } else {
                    if (m_game->isHexen()) {
                        hitFloor();
                    }
                    // P_ExplodeMissile(mo); TODO explode missile
                    return;
                }
            }

            if (m_game->isHexen() && flags & MF_COUNTKILL) // Blasted mobj falling
            {
                if (momz < -(23 * FRACUNIT)) {
                    dealDamage(nullptr, nullptr, 10000);
                }
            }

            if (z - momz > floorz) { // Spawn splashes, etc.
                hitFloor();
            }
        }

        /* Note (id):
     *  somebody left this after the setting momz to 0,
     *  kinda useless there.
     * cph - This was the a bug in the linuxdoom-1.10 source which
     *  caused it not to sync Doom 2 v1.9 demos. Someone
     *  added the above comment and moved up the following code. So
     *  demos would desync in close lost soul fights.
     * cph - revised 2001/04/15 -
     * This was a bug in the Doom/Doom 2 source; the following code
     *  is meant to make charging lost souls bounce off of floors, but it
     *  was incorrectly placed after momz was set to 0.
     *  However, this bug was fixed in Doom95, Final/Ultimate Doom, and
     *  the v1.10 source release (which is one reason why it failed to sync
     *  some Doom2 v1.9 demos)
     * I've added a comp_soul compatibility option to make this behavior
     *  selectable for PrBoom v2.3+. For older demos, we do this here only
     *  if we're in a compatibility level above Doom 2 v1.9 (in which case we
     *  mimic the bug and do it further down instead)
     */

        if (flags & MF_SKULLFLY &&
            (!m_game->m_comp[comp_soul] ||
             (m_game->m_compLevel > doom2_19_compatibility && m_game->m_compLevel < prboom_4_compatibility)))
            momz = -momz; // the skull slammed into something

        if (m_game->isHexen())
            z = floorz;
        if (momz < 0) {
            /* killough 11/98: touchy objects explode on impact */
            if (flags & MF_TOUCHY && intflags & MIF_ARMED && health > 0)
                dealDamage(nullptr, nullptr, health);
            else {
                if (flags2 & MF2_ICEDAMAGE && momz < -gravity * 8) {
                    tics = 1;
                    momx = 0;
                    momy = 0;
                    momz = 0;
                    return;
                }
                // heretic_note: probably not necessary?
                if (!m_game->isHeretic() && player)
                    player->jumpTics = 7;
                if (player && /* killough 5/12/98: exclude voodoo dolls */
                    // e6y
                    // Restoring original visual behaviour for demo_compatibility.
                    // Viewheight of consoleplayer should be decreased for a moment
                    // after voodoo doll hits the ground.
                    // This additional condition makes sense only for plutonia complevel
                    // when voodoo doll falls down after teleporting,
                    // but can be applied globally for all demo_compatibility complevels,
                    // because original sources do not exclude voodoo dolls from condition above,
                    // but Boom does it.
                    (m_game->hasDemoCompatibility() || playerID != -1) && momz < -gravity * 8 && !(flags2 & MF2_FLY)) {
                    // Squat down.
                    // Decrease viewheight for a moment
                    // after hitting the ground (hard),
                    // and utter appropriate sound.

                    player->deltaviewheight = momz >> 3;

                    if (m_game->isHeretic()) {
                        // S_StartMobjSound(mo, heretic_sfx_plroof); TODO start mobj sound
                        // P_AutoCorrectLookDir(player); TODO auto correct look dir
                    } else if (m_game->isHexen()) {
                        if (momz < -23 * FRACUNIT) {
                            // P_FallingDamage(player); TODO falling damage
                            // P_NoiseAlert(mo, mo); TODO noise alert
                        } else if (momz < -gravity * 12 && !player->morphTics) {
                            // S_StartMobjSound(mo, hexen_sfx_player_land); TODO sound
                            //     switch (player->pclass) {
                            //     case PCLASS_FIGHTER:
                            //         S_StartMobjSound(mo, hexen_sfx_player_fighter_grunt);
                            //         break;
                            //     case PCLASS_CLERIC:
                            //         S_StartMobjSound(mo, hexen_sfx_player_cleric_grunt);
                            //         break;
                            //     case PCLASS_MAGE:
                            //         S_StartMobjSound(mo, hexen_sfx_player_mage_grunt);
                            //         break;
                            //     default:
                            //         break;
                            //     }
                            // } else if (P_GetThingFloorType(mo) < FLOOR_LIQUID && !player->morphTics) {
                            //     S_StartMobjSound(mo, hexen_sfx_player_land);
                        }
                        // P_AutoCorrectLookDir(player);
                    }
                    //e6y: compatibility optioned
                    // else if (m_game->m_comp[comp_sound] || (health > 0)) /* cph - prevent "oof" when dead */
                    //     S_StartSound(mo, sfx_oof);
                } else if (m_game->isHexen() && type >= HEXEN_MT_POTTERY1 && type <= HEXEN_MT_POTTERY3) {
                    dealDamage(nullptr, nullptr, 25);
                }
            }
            momz = 0;
        }
        if (!m_game->isHexen())
            z = floorz;

        /* cph 2001/04/15 -
     * This is the buggy lost-soul bouncing code referenced above.
     * We've already set momz = 0 normally by this point, so it's useless.
     * However we might still have upward momentum, in which case this will
     * incorrectly reverse it, so we might still need this for demo sync
     */
        if (flags & MF_SKULLFLY && m_game->m_compLevel <= doom2_19_compatibility)
            momz = -momz; // the skull slammed into something

        if (info->m_crashstate && (flags & MF_CORPSE) && !(flags2 & MF2_ICEDAMAGE)) {
            setState((Statenum)info->m_crashstate);
            return;
        }

        if (!m_game->isRaven() && (flags & MF_MISSILE) && !(flags & MF_NOCLIP)) {
            // P_ExplodeMissile(mo); explode missile
            return;
        }
    } else if (flags2 & MF2_LOGRAV) {
        if (momz == 0)
            momz = -(gravity >> 3) * 2;
        else
            momz -= gravity >> 3;
    } else if (!(flags & MF_NOGRAVITY)) {
        if (momz == 0)
            momz = -gravity;
        momz -= gravity;
    }

    if (z + height > ceilingz) {
        /* cph 2001/04/15 -
     * Lost souls were meant to bounce off of ceilings;
     *  new comp_soul compatibility option added
     */
        if (!m_game->m_comp[comp_soul] && flags & MF_SKULLFLY)
            momz = -momz; // the skull slammed into something

        // hit the ceiling

        if (momz > 0)
            momz = 0;

        z = ceilingz - height;

        if (m_game->isHexen() && flags2 & MF2_FLOORBOUNCE) {
            // if (info->m_seesound) {
            //     S_StartMobjSound(mo, info->seesound); TODO sound
            // }
            return;
        }

        /* cph 2001/04/15 -
     * We might have hit a ceiling but had downward momentum (e.g. ceiling is
     *  lowering on us), so for old demos we must still do the buggy
     *  momentum reversal here
     */
        if (m_game->m_comp[comp_soul] && flags & MF_SKULLFLY)
            momz = -momz; // the skull slammed into something

        if ((flags & MF_MISSILE) && (m_game->isHexen() || !(flags & MF_NOCLIP))) {
            if (m_game->isHexen() && type == HEXEN_MT_LIGHTNING_CEILING) {
                return;
            }
            if (m_game->isRaven() && subsector->sector->ceilingpic.m_name == m_game->m_skyFlatName) {
                if (type == m_game->m_mtSkullPop) {
                    momx = momy = 0;
                    momz = -FRACUNIT;
                } else if (type == HEXEN_MT_HOLY_FX) {
                    // P_ExplodeMissile(mo); TODO explode missile
                } else {
                    m_game->m_playManager.removeMobj(ref(this));
                }
                return;
            }
            // P_ExplodeMissile(mo); TODO explode missile
            return;
        }
    }
}

void Mobj::think() {
    // killough 11/98:
    // removed old code which looked at target references
    // (we use pointer reference counting now)

    // TODO music
    // if (type == MT_MUSICSOURCE) {
    //     MusInfoThinker(mobj);
    //     return;
    // }

    PrevX = x;
    PrevY = y;
    PrevZ = z;

    auto& map = m_game->m_map;
    Player* player = dyn_cast<Player>(this);
    int playerID = m_game->getPlayerID(player);

    // momentum movement
    map.m_blockingMobj = nullptr;
    if (momx | momy || flags & MF_SKULLFLY) {
        XYMovement();
        intflags &= ~MIF_SCROLLING;
        if (isMarkedForDeletion()) // cph - Must've been removed
            return; // killough - mobj was removed
        // } else if (flags2 & MF2_BLASTED) { // Reset to not blasted when momentums are gone
        //     ResetBlasted(mobj); TODO blasted ?
    }

    // TODO probably some heretic / hexen bullshit
    if (flags2 & MF2_FLOATBOB) { // Floating item bobbing motion
        // z = floorz + (m_game->isHexen() ? special1.i : 0) + FloatBobOffsets[(health++) & 63];
    } else if (z != floorz || momz || map.m_blockingMobj) {
        //     if (flags2 & MF2_PASSMOBJ) {
        //         Mobj* onmo = nullptr;

        //         if (!(onmo = P_CheckOnmobj(mobj))) {
        //             P_ZMovement(mobj);

        //             // This bug is part of the original source
        //             if (m_game->isHexen() && player && flags & MF2_ONMOBJ) {
        //                 flags2 &= ~MF2_ONMOBJ;
        //             }

        //             if (map_format.zdoom) {
        //                 flags2 &= ~MF2_ONMOBJ;
        //             }
        //         } else {
        //             if (player) {
        //                 if (map_format.hexen) {
        //                     fixed_t gravity = P_MobjGravity(mobj);

        //                     if (m_game->isHexen() && momz < -gravity * 8 && !(flags2 & MF2_FLY)) {
        //                         PlayerLandedOnThing(mobj, onmo, gravity);
        //                     }
        //                     if (onmo->z + onmo->height - z <= 24 * FRACUNIT) {
        //                         player->viewheight -= onmo->z + onmo->height - z;
        //                         player->deltaviewheight = (g_viewheight - player->viewheight) >> 3;
        //                         z = onmo->z + onmo->height;
        //                         flags2 |= MF2_ONMOBJ;
        //                         momz = 0;
        //                     } else { // hit the bottom of the blocking mobj
        //                         momz = 0;
        //                     }
        //                 } else {
        //                     if (momz < 0) {
        //                         flags2 |= MF2_ONMOBJ;
        //                         momz = 0;
        //                     }
        //                     if (onmo->player || onmo->type == HERETIC_MT_POD) {
        //                         momx = onmo->momx;
        //                         momy = onmo->momy;
        //                         if (onmo->z < onmo->floorz) {
        //                             z += onmo->floorz - onmo->z;
        //                             if (onmo->player) {
        //                                 onmo->player->viewheight -= onmo->floorz - onmo->z;
        //                                 onmo->player->deltaviewheight = (g_viewheight - onmo->player->viewheight) >> 3;
        //                             }
        //                             onmo->z = onmo->floorz;
        //                         }
        //                     }
        //                 }
        //             } else if (map_format.zdoom) {
        //                 momz = 0;

        //                 if (onmo->z + onmo->height - z <= 24 * FRACUNIT) {
        //                     z = onmo->z + onmo->height;
        //                     flags2 |= MF2_ONMOBJ;
        //                 }
        //             }
        //         }
        //     } else
        ZMovement();
        if (isMarkedForDeletion()) // cph - Must've been removed
            return; // killough - mobj was removed
    }
    // raven_note: are the intflags irrelevant when compatibility is enabled?
    else if (!m_game->isRaven() && !(momx | momy) && !isSentient()) { // non-sentient objects at rest
        intflags |= MIF_ARMED; // arm a mine which has come to rest

        // killough 9/12/98: objects fall off ledges if they are hanging off
        // slightly push off of ledge if hanging more than halfway off

        if (z > dropoffz && // Only objects contacting dropoff
            !(flags & MF_NOGRAVITY) && // Only objects which fall
            !m_game->m_comp[comp_falloff]) // Not in old demos
            map.applyTorque(this); // Apply torque
        else
            intflags &= ~MIF_FALLING, gear = 0; // Reset torque
    }

    if (m_game->m_mapFormat->mobjInSpecialSector(this))
        return;

    // cycle through states,
    // calling action functions at transitions
    if (tics != -1) {
        tics--;

        // you can cycle through multiple states in a tic

        // raven's cycle code is only here (i.e., not in every call to P_SetMobjState)
        // not sure about ramifications of moving loop inside all state calls
        if (m_game->isRaven()) {
            while (!tics) {
                if (!setState(state->m_nextState))
                    return; // freed itself
            }
        } else if (!tics && !setState(state->m_nextState)) {
            return; // freed itself
        }
    } else {
        // check for nightmare respawn

        if (!(flags & MF_COUNTKILL))
            return;

        if (!m_game->m_skillInfo.respawn_time)
            return;

        movecount++;

        if (movecount < m_game->m_skillInfo.respawn_time * 35)
            return;

        if (m_game->m_playManager.m_levelTime & 31)
            return;

        if (m_game->m_rng.random(pr_respawn) > 4)
            return;

        // P_NightmareRespawn(mobj); TODO nightmare respawn
    }
}

// Certain functions assume that a mobj_t pointer is non-NULL,
// causing a crash in some situations where it is NULL.  Vanilla
// Doom did not crash because of the lack of proper memory
// protection. This function substitutes NULL pointers for
// pointers to a dummy mobj, to avoid a crash.
std::shared_ptr<Mobj> Mobj::substNullMobj(std::shared_ptr<Mobj> mobj, Game* game) {
    if (mobj == NULL) {
        static std::shared_ptr<Mobj> dummy_mobj = std::make_shared<Mobj>(game);

        dummy_mobj->x = 0;
        dummy_mobj->y = 0;
        dummy_mobj->z = 0;
        dummy_mobj->flags = 0;

        mobj = dummy_mobj;
    }

    return mobj;
}

void Mobj::scream(Mobj& mobj) {
    // TODO sound
    // int sound;

    // if (heretic)
    //     return Heretic_A_Scream(actor);
    // if (hexen)
    //     return Hexen_A_Scream(actor);

    // switch (actor->info->deathsound) {
    // case 0:
    //     return;

    // case sfx_podth1:
    // case sfx_podth2:
    // case sfx_podth3:
    //     sound = sfx_podth1 + P_Random(pr_scream) % 3;
    //     break;

    // case sfx_bgdth1:
    // case sfx_bgdth2:
    //     sound = sfx_bgdth1 + P_Random(pr_scream) % 2;
    //     break;

    // default:
    //     sound = actor->info->deathsound;
    //     break;
    // }

    // // Check for bosses.
    // if (actor->flags2 & (MF2_BOSS | MF2_FULLVOLSOUNDS))
    //     S_StartVoidSound(sound); // full volume
    // else
    //     S_StartMobjSound(actor, sound);
}

void Mobj::pain(Mobj& mobj) {
    //   if (mobj->info->painsound) TODO sound
    //     S_StartMobjSound(mobj, mobj->info->painsound);
}

void Mobj::fall(Mobj& mobj) {
    mobj.flags &= ~MF_SOLID;
}

void Mobj::faceTarget(Mobj& actor) {
    if (!actor.target)
        return;
    Game* game = actor.getGame();

    actor.flags &= ~MF_AMBUSH;
    actor.angle = game->pointToAngle2(actor.x, actor.y, actor.target->x, actor.target->y);
    if (actor.target->flags & MF_SHADOW) { // killough 5/5/98: remove dependence on order of evaluation:
        int t = game->m_rng.random(pr_facetarget);
        actor.angle.m_value += (t - game->m_rng.random(pr_facetarget)) << 21;
    }
}

}