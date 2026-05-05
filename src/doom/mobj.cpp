#include "mobj.hpp"
#include "doom/game.hpp"
#include "doom/play/thinker.hpp"
#include <algorithm>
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
        }
        else if (m_game->m_skillInfo.monster_health_factor) {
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

bool Mobj::isInfightingImmune(Mobj* source) const {
    return m_game->m_mobjInfo[type].m_infighting_group != IG_DEFAULT &&
    m_game->m_mobjInfo[type].m_infighting_group == m_game->m_mobjInfo[source->type].m_infighting_group;
}

void Mobj::unlinkFromPosition() {
    if (!(flags & MF_NOSECTOR)) {
        std::erase(subsector->sector->m_mobjs, this);
        m_touchingSectors.clear();
        std::erase(subsector->sector->m_touchingMobjs, this);
        subsector = nullptr;
    }

    if (!(flags & MF_NOBLOCKMAP) && m_bmapList) {
        std::erase(*m_bmapList, this);
        m_bmapList = nullptr;
    }
}

void Mobj::linkFromPosition() {
    Subsector* ss = subsector = m_game->pointInSubsector(x, y);
    if(!(flags & MF_NOSECTOR)) {
        ss->sector->m_mobjs.push_back(this);

        m_game->m_map.createSecnodeList(*m_game, this, x, y);
    }

    if(!(flags & MF_NOBLOCKMAP)) {
        auto& bmap = m_game->m_map.m_blockmap;
        int blockx = Map::getSafeBlockX(x - bmap.m_xOrigin);
        int blocky = Map::getSafeBlockY(y - bmap.m_yOrigin);
        if (blockx>=0 && blockx < bmap.m_columns && blocky>=0 && blocky < bmap.m_rows) {
            m_bmapList = &bmap.m_mobjs[blocky*bmap.m_columns+blockx];
            m_bmapList->push_back(this);
        }
    }
}

bool Mobj::setState(Statenum state) {
    std::unordered_set<Statenum> visited;

    while(true) {
        if(state == m_game->m_nullState) {
            this->state = nullptr;
            m_game->m_playManager.removeMobj(std::static_pointer_cast<Mobj>(shared_from_this()));
            return false;
        }

        if(visited.contains(state)) {
            return true;
        }

        auto& st = m_game->m_states[state];
        this->state = &st;
        tics = st.m_tics;
        spritenum = st.m_sprite;
        frame = st.m_frame;

        if(st.m_action.mobjFn) {
            st.m_action.mobjFn(*this);
        }

        if(st.m_frame != 0) {
            return true;
        }

        visited.insert(state);

        state = st.m_nextState;
    }

    return true;
}

void Mobj::kill(Mobj* source) {
    flags &= ~(MF_SHOOTABLE|MF_FLOAT|MF_SKULLFLY);

    if (type != MT_SKULL)
        flags &= ~MF_NOGRAVITY;

    flags |= MF_CORPSE|MF_DROPOFF;
    height.m_value >>= 2;

    // heretic
    flags2 &= ~MF2_PASSMOBJ;

    // if (
    //     m_game->isMBF21() || (
    //     m_game->m_compLevel == mbf_compatibility &&
    //     !prboom_comp[PC_MBF_REMOVE_THINKER_IN_KILLMOBJ].state
    //     )
    // )
    // {
    //     // killough 8/29/98: remove from threaded list
    //     m_game->m_playManager.updateThinkerClass(shared_from_this());
    // }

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

    Player* sourcePlayer = source ? dynamic_cast<Player*>(source) : nullptr;
    if (sourcePlayer)
    {
        // count for intermission
        // if (flags & MF_COUNTKILL) {
        //     dsda_WatchKill(source->player, this);
        // }
        if (auto player = dynamic_cast<Player*>(this)) {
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
    //                 if(auto lastPlayer = dynamic_cast<Player*>(lastenemy.get()))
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

    if(m_game->isHexen()) {
        if (flags2 & MF2_FIREDAMAGE) {
            if (type == HEXEN_MT_FIGHTER_BOSS
                    || type == HEXEN_MT_CLERIC_BOSS
                    || type == HEXEN_MT_MAGE_BOSS) {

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
            }
            else if (type == HEXEN_MT_TREEDESTRUCTIBLE) {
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
        else */if (type == HEXEN_MT_TREEDESTRUCTIBLE) {
            height = 24 * FRACUNIT;
        }

        if (health < -(getSpawnHealth() >> 1) && info->m_xdeathstate) {
            // Extreme death
            setState((Statenum)info->m_xdeathstate);
        }
        else {
        // Normal death
            if ((type == HEXEN_MT_FIREDEMON) &&
                    (z <= floorz + 2 * FRACUNIT) &&
                    (info->m_xdeathstate)) {
                // This is to fix the imps' staying in fall state
                setState((Statenum)info->m_xdeathstate);
            }
            else {
                setState((Statenum)info->m_deathstate);
            }
        }
    }
    else
    {
        int xdeath_limit = m_game->isHeretic() ? (getSpawnHealth() >> 1) : getSpawnHealth();
        if (health < -xdeath_limit && info->m_xdeathstate) setState((Statenum)info->m_xdeathstate);
        else setState((Statenum)info->m_deathstate);
    }

    tics -= m_game->m_rng.random(pr_killtics)&3;

    if (m_game->isRaven()) return;

    if (tics < 1) tics = 1;

    // In Chex Quest, monsters don't drop items.
    if (m_game->m_mission == Mission::tc_chex) {
        return;
    }

    // Drop stuff.
    // This determines the kind of object spawned
    // during the death frame of a thing.

    if (info->m_droppeditem == MT_NULL) return;

    auto mo = m_game->m_playManager.spawnMobj<Mobj>(x,y,ONFLOORZ, info->m_droppeditem);
    mo->flags |= MF_DROPPED;    // special versions of items

    if (momx == 0 && momy == 0) {
        flags |= MF_FOREGROUND;
    }
}

void Mobj::dealDamage(Mobj* inflictor, Mobj* source, int damage) {
    /* killough 8/31/98: allow bouncers to take damage */
    if (!(flags & (MF_SHOOTABLE | MF_BOUNCES))) return; // shouldn't happen...

    if (health <= 0) {
        // hexen
        if (inflictor && inflictor->flags2 & MF2_ICEDAMAGE) {
            return;
        }
        else if (flags & MF_ICECORPSE) {  // frozen
            tics = 1;
            momx = momy = 0;
        }
        return;
    }

    Player* player = dynamic_cast<Player*>(this);
    Player* sourcePlayer = source ? dynamic_cast<Player*>(source) : nullptr;

    // hexen has a different order of checks
    if (m_game->isHexen())
    {
        if ((flags2 & MF2_INVULNERABLE) && damage < 10000)
        {                           // mobj is invulnerable
            if (player) return;             // for player, no exceptions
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
            }
            else{
                return;
            }
        }
        if (player) {
            if (damage < 1000 && ((player->cheats & CF_GODMODE)
                                    || player->powers[pw_invulnerability])) {
                return;
            }
        }
    }

    if (flags & MF_SKULLFLY) {
        if (m_game->isHeretic() && type == HERETIC_MT_MINOTAUR) return;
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

    if (
        inflictor &&
        !(flags & MF_NOCLIP) && // hexen_note: not done in hexen, does it matter?
        !(
        source &&
        sourcePlayer &&
        (m_game->isHexen() || m_game->m_weaponInfo[sourcePlayer->readyweapon].flags & WPF_NOTHRUST)
        ) &&
        !(inflictor->flags2 & MF2_NODMGTHRUST)
    ) {
        unsigned ang = m_game->pointToAngle2(inflictor->x, inflictor->y, x, y);

        Fixed thrust = damage * (FRACUNIT >> 3) * m_game->m_thrustFactor / info->m_mass;

        // make fall forwards sometimes
        if ( damage < 40 && damage > health
            && z - inflictor->z > 64*FRACUNIT
            && m_game->m_rng.random(pr_damagemobj) & 1) {
            ang += ANG180;
            thrust.m_value *= 4;
        }

        ang >>= ANGLETOFINESHIFT;

        if (source && sourcePlayer && (source == inflictor)
            && sourcePlayer->powers[pw_weaponlevel2]
            && sourcePlayer->readyweapon == wp_staff) {
            // Staff power level 2
            momx += Fixed::mul(10 * FRACUNIT, m_game->m_fineCosine[ang]);
            momy += Fixed::mul(10 * FRACUNIT, m_game->m_fineSine[ang]);
            if (!(flags & MF_NOGRAVITY)) {
                momz += 5 * FRACUNIT;
            }
        }
        else {
            momx += Fixed::mul(thrust, m_game->m_fineCosine[ang]);
            momy += Fixed::mul(thrust, m_game->m_fineSine[ang]);
        }

        /* killough 11/98: thrust objects hanging off ledges */
        if (intflags & MIF_FALLING && gear >= MAXGEAR) gear = 0;
    }

    if(player) {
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
                target = std::dynamic_pointer_cast<Mobj>(source->shared_from_this());
            }
            if (player && inflictor && !player->chickenTics) {
                // Check for flame death
                if ((inflictor->flags2 & MF2_FIREDAMAGE)
                    || ((inflictor->type == HERETIC_MT_PHOENIXFX1)
                        && (health > -50) && (damage > 25))) {
                    flags2 |= MF2_FIREDAMAGE;
                }
            }
        }
        else if (m_game->isHexen()) {
            if (inflictor) {
                // check for special fire damage or ice damage deaths
                if (inflictor->flags2 & MF2_FIREDAMAGE) {
                    if (player && !player->morphTics) {
                        // Check for flame death
                        if (health > -50 && damage > 25) {
                            flags2 |= MF2_FIREDAMAGE;
                        }
                    }
                    else {
                        flags2 |= MF2_FIREDAMAGE;
                    }
                }
                else if (inflictor->flags2 & MF2_ICEDAMAGE) {
                    flags2 |= MF2_ICEDAMAGE;
                }
            }
            if (source && (source->type == HEXEN_MT_MINOTAUR)) {
                // Minotaur's kills go to his master
                Mobj* master = source->special1.m;
                if (auto masterPlayer = dynamic_cast<Player*>(master)) {
                    source = master;
                }
            }
            if (sourcePlayer && (sourcePlayer->readyweapon == wp_fourth)) {
                // Always extreme death from fourth weapon
                health = -5000;
            }
        }

        target->kill(source);
        return;
    }

    // killough 9/7/98: keep track of targets so that friends can help friends
    if (m_game->hasMBFFeatures()) {
        /* If target is a player, set player's target to source,
        * so that a friend can tell who's hurting a player
        */
        if (player) {
            target = std::static_pointer_cast<Mobj>(source->shared_from_this());
        }

        /* killough 9/8/98:
        * If target's health is less than 50%, move it to the front of its list.
        * This will slightly increase the chances that enemies will choose to
        * "finish it off", but its main purpose is to alert friends of danger.
        */
        if (health*2 < getSpawnHealth()) {
            auto& container = m_game->m_playManager.m_thinkers[flags & MF_FRIEND ?
                    th_friends : th_enemies];
            auto it = std::find(container.begin(), container.end(), shared_from_this());

            container.push_back(*it);
            container.erase(it);
        }
    }

    bool justhit = false;

    if (!(m_game->m_skillInfo.flags & SI_NO_PAIN) &&
            m_game->m_rng.random(pr_painchance) < info->m_painchance &&
            !(flags & MF_SKULLFLY)) { //killough 11/98: see below
        if (m_game->isHexen() && inflictor && inflictor->type >= HEXEN_MT_LIGHTNING_FLOOR &&
                                inflictor->type <= HEXEN_MT_LIGHTNING_ZAP) {
            if (m_game->m_rng.random(pr_hexen) < 96) {
                flags |= MF_JUSTHIT;    // fight back!
                setState((Statenum)info->m_painstate);
            }
            else {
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
        }
        else {
            if (m_game->hasMBFFeatures()) justhit = true;
            else flags |= MF_JUSTHIT; // fight back!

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

    reactiontime = 0;           // we're awake now...

    /* killough 9/9/98: cleaned up, made more consistent: */
    //e6y: Monsters could commit suicide in Doom v1.2 if they damaged themselves by exploding a barrel
    if (
        source &&
        (source != this || m_game->m_compLevel == doom_12_compatibility) &&
        !(source->flags2 & MF2_DMGIGNORED) &&
        (!threshold || flags2 & MF2_NOTHRESHOLD) &&
        ((source->flags ^ flags) & MF_FRIEND || m_game->m_monsterInfighting || !m_game->hasMBFFeatures()) &&
        !(
        m_game->isRaven() && (
            source->flags2 & MF2_BOSS ||
            (type == HERETIC_MT_SORCERER2 && source->type == HERETIC_MT_WIZARD) ||
            type == HEXEN_MT_BISHOP ||
            type == HEXEN_MT_MINOTAUR ||
            (type == HEXEN_MT_CENTAUR && source->type == HEXEN_MT_CENTAURLEADER) ||
            (type == HEXEN_MT_CENTAURLEADER && source->type == HEXEN_MT_CENTAUR)
        )
        ) &&
        !isInfightingImmune(source)
    ) {
        /* if not intent on another player, chase after this one
        *
        * killough 2/15/98: remember last enemy, to prevent
        * sleeping early; 2/21/98: Place priority on players
        * killough 9/9/98: cleaned up, made more consistent:
        */

        Player* lastEnemyPlayer = dynamic_cast<Player*>(lastenemy.get());

        if (
        !lastenemy ||
        lastenemy->health <= 0 ||
        (
            !m_game->hasMBFFeatures() ?
            !lastEnemyPlayer :
            !((flags ^ lastenemy->flags) & MF_FRIEND) && target.get() != source
        )
        ) { // remember last enemy - killough
            lastenemy = target;
        }

        target = std::static_pointer_cast<Mobj>(source->shared_from_this());       // killough 11/98
        threshold = BASETHRESHOLD;
        if (state == &m_game->m_states[info->m_spawnstate]
            && info->m_seestate != m_game->m_nullState) {
            setState((Statenum)info->m_seestate);
        }
    }

    /* killough 11/98: Don't attack a friend, unless hit by that friend.
    * cph 2006/04/01 - implicitly this is only if mbf_features */
    if(!m_game->hasDemoCompatibility() && justhit && (target.get() == source || !target || !(flags & flags & MF_FRIEND))) {
        flags |= MF_JUSTHIT;    // fight back!
    }
}

}