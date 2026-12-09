#include "mobj.hpp"
#include "cast.hpp"
#include "doom/defs.hpp"
#include "doom/fixed.hpp"
#include "doom/game.hpp"
#include "doom/info.hpp"
#include "doom/linespecial.hpp"
#include "doom/math.hpp"
#include "doom/play/ceiling.hpp"
#include "doom/map_iterators.hpp"
#include "doom/play/map.hpp"
#include "doom/play/plat.hpp"
#include "doom/play/thinker.hpp"
#include "doom/sounds.hpp"
#include "doom/specials.hpp"
#include "utils.hpp"
#include "wad_manager.hpp"

namespace doom {

int Mobj::getSpawnHealth() const {
    if (type == MT_SKULL || flags & MF_COUNTKILL) {
        int result;
        if (flags & MF_FRIEND) {
            if (m_game->m_skillInfo->friend_health_factor) {
                result = Fixed::mul(info->m_spawnhealth, m_game->m_skillInfo->friend_health_factor);

                return result > 0 ? result : 1;
            }
        } else if (m_game->m_skillInfo->monster_health_factor) {
            result = Fixed::mul(info->m_spawnhealth, m_game->m_skillInfo->monster_health_factor);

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
    if (!(this->flags & MF_NOSECTOR)) {
        /* invisible things don't need to be in sector list
       * unlink from subsector
       *
       * killough 8/11/98: simpler scheme using pointers-to-pointers for prev
       * pointers, allows head node pointers to be treated like everything else
       */

        Mobj** sprev = this->sprev;
        Mobj* snext = this->snext;
        if ((*sprev = snext)) // unlink from sector list
            snext->sprev = sprev;

        // phares 3/14/98
        //
        // Save the sector list pointed to by touching_sectorlist.
        // In P_SetThingPosition, we'll keep any nodes that represent
        // sectors the Thing still touches. We'll add new ones then, and
        // delete any nodes for sectors the Thing has vacated. Then we'll
        // put it back into touching_sectorlist. It's done this way to
        // avoid a lot of deleting/creating for nodes, when most of the
        // time you just get back what you deleted anyway.
        //
        // If this Thing is being removed entirely, then the calling
        // routine will clear out the nodes in sector_list.

        m_game->m_map.m_sectorList = this->touching_sectorlist;
        this->touching_sectorlist = nullptr; //to be restored by P_SetThingPosition
    }

    if (!(this->flags & MF_NOBLOCKMAP)) {
        /* inert things don't need to be in blockmap
        *
        * killough 8/11/98: simpler scheme using pointers-to-pointers for prev
        * pointers, allows head node pointers to be treated like everything else
        *
        * Also more robust, since it doesn't depend on current position for
        * unlinking. Old method required computing head node based on position
        * at time of unlinking, assuming it was the same position as during
        * linking.
        */

        Mobj *bnext, **bprev = this->bprev;
        if (bprev && (*bprev = bnext = this->bnext)) // unlink from block map
            bnext->bprev = bprev;
    }
}

void Mobj::linkFromPosition() {
    auto& map = m_game->m_map;
    Subsector* ss = this->subsector = m_game->pointInSubsector(this->x, this->y);
    if (ss) m_sectorIndex = ss->sector->m_sectorIndex;
    if (!(this->flags & MF_NOSECTOR)) {
        // invisible things don't go into the sector links

        // killough 8/11/98: simpler scheme using pointer-to-pointer prev
        // pointers, allows head nodes to be treated like everything else

        Mobj** link = &ss->sector->thinglist;
        Mobj* snext = *link;
        if ((this->snext = snext)) snext->sprev = &this->snext;
        this->sprev = link;
        *link = this;

        // phares 3/16/98
        //
        // If sector_list isn't NULL, it has a collection of sector
        // nodes that were just removed from this Thing.

        // Collect the sectors the object will live in by looking at
        // the existing sector_list and adding new nodes and deleting
        // obsolete ones.

        // When a node is deleted, its sector links (the links starting
        // at sector_t->touching_thinglist) are broken. When a node is
        // added, new sector links are created.

        map.createSecnodeList(this, this->x, this->y);
        this->touching_sectorlist = map.m_sectorList; // Attach to Thing's mobj_t
        map.m_sectorList = nullptr; // clear for next time
    }

    // link into blockmap
    if (!(this->flags & MF_NOBLOCKMAP)) {
        auto& bmap = map.m_blockmap;
        // inert things don't need to be in blockmap
        int blockx = map.getSafeBlockX(this->x - bmap.m_xOrigin);
        int blocky = map.getSafeBlockY(this->y - bmap.m_yOrigin);
        if (blockx >= 0 && blockx < bmap.m_columns && blocky >= 0 && blocky < bmap.m_rows) {
            // killough 8/11/98: simpler scheme using pointer-to-pointer prev
            // pointers, allows head nodes to be treated like everything else

            Mobj** link = &bmap.m_blocklinks[blocky * bmap.m_columns + blockx];
            Mobj* bnext = *link;
            if ((this->bnext = bnext)) bnext->bprev = &this->bnext;
            this->bprev = link;
            *link = this;
        } else // thing is off the map
            this->bnext = nullptr, this->bprev = nullptr;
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

        if (visited.contains(state)) break;

        auto& st = m_game->m_states[state];
        this->state = &st;
        tics = st.m_tics;
        spritenum = st.m_sprite;
        frame = st.m_frame;

        if (st.m_action.mobjFn) {
            st.m_action.mobjFn(*this);
        }

        if (tics != 0) break;

        visited.insert(state);

        state = st.m_nextState;
    }

    return true;
}

void Mobj::kill(Mobj* source) {
    flags &= ~(MF_SHOOTABLE | MF_FLOAT | MF_SKULLFLY);

    if (type != MT_SKULL) flags &= ~MF_NOGRAVITY;

    flags |= MF_CORPSE | MF_DROPOFF;
    height.m_value >>= 2;

    // heretic
    flags2 &= ~MF2_PASSMOBJ;

    if (m_game->isMBF21() ||
        (m_game->m_compLevel == mbf_compatibility && !m_game->m_prboomComp[PC_MBF_REMOVE_THINKER_IN_KILLMOBJ].state)) {
        // killough 8/29/98: remove from threaded list
        m_game->m_playManager.updateThinkerClass(shared_from_this());
    }

    if (!((flags ^ MF_COUNTKILL) & (MF_FRIEND | MF_COUNTKILL))) m_game->m_totalLive--;

    // dsda_WatchDeath(this);

    if (m_game->m_mapFormat->hexen && special) {
        if (!m_game->isHexen() || (flags & MF_COUNTKILL || type == HEXEN_MT_ZBELL)) { // Initiate monster death actions
            // if (m_game->isHexen() && type == HEXEN_MT_SORCBOSS) {
            //     byte dummyArgs[3] = {0, 0, 0};
            //     P_StartACS(special, 0, dummyArgs, this, NULL, 0);
            // } else {
            m_game->m_mapFormat->executeLineSpecial(
                special,
                special_args,
                NULL,
                0,
                m_game->m_mapInfoManager.flags & MI_ACTIVATE_OWN_DEATH_SPECIALS ? this : source);
            // }
        }
    }

    if (source && source->player) {
        // count for intermission
        if (this->flags & MF_COUNTKILL) {
            // dsda_WatchKill(source->player, this);
            source->player->killcount++;
        }
        if (this->player) {
            source->player->frags[m_game->getPlayerID(this->player)]++;

            if (m_game->isHeretic() && this != source) {
                if (source->player == &m_game->m_players[m_game->m_consolePlayer]) {
                    m_game->startVoidSound(heretic_sfx_gfrag);
                }
                if (source->player->chickenTics) { // Make a super chicken
                    source->player->givePower(pw_weaponlevel2);
                }
            }
        }
    } else if (flags & MF_COUNTKILL) { /* Add to kills tally */
        if ((m_game->m_compLevel < lxdoom_1_compatibility) || !m_game->m_netGame) {
            if (!m_game->m_netGame) {
                // dsda_WatchKill(&players[0], target);
                m_game->m_players[0].killcount++;
            } else if (!m_game->m_deathmatch) {
                if (lastenemy && lastenemy->health > 0) {
                    if (lastenemy->player) lastenemy->player->killcount++;
                    // dsda_WatchKill(lastPlayer, target);
                } else {
                    for (size_t i = 0; i < m_game->m_maxPlayers; i++) {
                        if (m_game->m_playerInfo[i].m_inGame) {
                            // dsda_WatchKill(info.m_player, target);
                            m_game->m_players[i].killcount++;
                            break;
                        }
                    }
                }
            }
        } else if (!m_game->m_deathmatch) {
            // try and find a player to give the kill to, otherwise give the
            // kill to a random player.  this fixes the missing monsters bug
            // in coop - rain
            // CPhipps - not a bug as such, but certainly an inconsistency.
            if (target->lastenemy && target->lastenemy->health > 0 && target->lastenemy->player) { // Fighting a player
                target->lastenemy->player->killcount++; // dsda_WatchKill(target->lastenemy->player, target);
            } else {
                // cph - randomely choose a player in the game to be credited
                //  and do it uniformly between the active players
                unsigned int activeplayers = 0;

                for (size_t player = 0; player < m_game->m_maxPlayers; player++) {
                    auto& info = m_game->m_playerInfo[player];
                    if (info.m_inGame) activeplayers++;
                }

                if (activeplayers) {
                    int player = m_game->m_rng.random(pr_friends) % activeplayers;

                    for (size_t i = 0; i < m_game->m_maxPlayers; i++) {
                        auto& info = m_game->m_playerInfo[i];
                        if (info.m_inGame && !player--) {
                            // dsda_WatchKill(&players[i], target);
                            m_game->m_players[i].killcount++;
                        }
                    }
                }
            }
        }
    }

    if (player) player->kill(source, this);

    if (m_game->isHexen()) {
        if (flags2 & MF2_FIREDAMAGE) {
            if (type == HEXEN_MT_FIGHTER_BOSS || type == HEXEN_MT_CLERIC_BOSS || type == HEXEN_MT_MAGE_BOSS) {
                switch (type) {
                case HEXEN_MT_FIGHTER_BOSS:
                    target->startSound(hexen_sfx_player_fighter_burn_death);
                    setState(HEXEN_S_PLAY_F_FDTH1);
                    return;
                case HEXEN_MT_CLERIC_BOSS:
                    target->startSound(hexen_sfx_player_cleric_burn_death);
                    setState(HEXEN_S_PLAY_C_FDTH1);
                    return;
                case HEXEN_MT_MAGE_BOSS:
                    target->startSound(hexen_sfx_player_mage_burn_death);
                    setState(HEXEN_S_PLAY_M_FDTH1);
                    return;
                default:
                    break;
                }
            } else if (type == HEXEN_MT_TREEDESTRUCTIBLE) {
                setState(HEXEN_S_ZTREEDES_X1);
                height = 24 * FRACUNIT;
                target->startSound(hexen_sfx_tree_explode);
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

    if (m_game->isRaven()) return;

    if (tics < 1) tics = 1;

    // In Chex Quest, monsters don't drop items.
    if (WadManager::get()->getMission() == Mission::tc_chex) {
        return;
    }

    // Drop stuff.
    // This determines the kind of object spawned
    // during the death frame of a thing.

    if (info->m_droppeditem == MT_NULL) return;

    auto mo = m_game->m_playManager.spawnMobj<Mobj>(x, y, ONFLOORZ, info->m_droppeditem);
    mo->flags |= MF_DROPPED; // special versions of items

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
        } else if (flags & MF_ICECORPSE) { // frozen
            tics = 1;
            momx = momy = 0;
        }
        return;
    }

    Player* sourcePlayer = source ? source->player : nullptr;

    // hexen has a different order of checks
    if (m_game->isHexen()) {
        if ((flags2 & MF2_INVULNERABLE) && damage < 10000) { // mobj is invulnerable
            if (player) return; // for player, no exceptions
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
        if (m_game->isHeretic() && type == HERETIC_MT_MINOTAUR) return;
        momx = momy = momz = 0;
    }

    if (flags2 & MF2_DORMANT) {
        // Invulnerable, and won't wake up
        return;
    }

    if (player && m_game->m_skillInfo->damage_factor) {
        damage = Fixed::mul(damage, m_game->m_skillInfo->damage_factor);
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
        if (intflags & MIF_FALLING && gear >= MAXGEAR) gear = 0;
    }

    if (player && !player->dealDamage(this, inflictor, source, damage)) {
        return;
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
                if (master->player) {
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
            if (it != container.end()) {
                container.erase(it);
            }
            container.push_back(shared_from_this());
        }
    }

    bool justhit = false;

    if (!(m_game->m_skillInfo->flags & SI_NO_PAIN) && m_game->m_rng.random(pr_painchance) < info->m_painchance &&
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
            if (m_game->isHexen() && inflictor && inflictor->type == HEXEN_MT_POISONCLOUD) {
                if (flags & MF_COUNTKILL && m_game->m_rng.random(pr_hexen) < 128
                    /*&& !S_GetSoundPlayingInfo(target, hexen_sfx_puppybeat)*/) {
                    if ((type == HEXEN_MT_CENTAUR) || (type == HEXEN_MT_CENTAURLEADER) || (type == HEXEN_MT_ETTIN)) {
                        target->startSound(hexen_sfx_puppybeat);
                    }
                }
            }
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

        if (!lastenemy || lastenemy->health <= 0 ||
            (!m_game->hasMBFFeatures() ? !lastenemy->player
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

    Player* player = this->player;

    if (flags & MF_FLY) {
        friction = FRICTION_FLY;
    } else {
        if (!(flags & (MF_NOCLIP | MF_NOGRAVITY)) &&
            (m_game->hasMBFFeatures() || (player && !m_game->hasCompatibility())) && m_game->m_variableFriction) {
            Sector* sec;
            for (SecNode* m = this->touching_sectorlist; m; m = m->m_tnext) {
                if ((sec = m->m_sector)->flags & SECF_FRICTION &&
                    (sec->friction < friction || friction == ORIG_FRICTION) &&
                    (this->z <= sec->floorheight ||
                     (sec->heightsec != -1 && this->z <= m_game->m_map.m_sectors[sec->heightsec].floorheight &&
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
    m_game->m_mapFormat->applySectorMovementSpecial(this, special);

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
                    Player* blockingPlayer = map.m_blockingMobj->player;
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
                            if (info->m_seesound) {
                                startSound(info->m_seesound);
                            }
                            return;
                        } else { // Struck a player/creature
                            explodeMissile();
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
                            if (info->m_seesound) {
                                startSound(info->m_seesound);
                            }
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
                        if (abs((int)angle - (int)map.m_blockingMobj->angle) >> 24 > 45) goto explode;
                        if (type == HEXEN_MT_HOLY_FX) goto explode;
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
                    map.m_ceilingLine->backsector->ceilingpic.m_textureTableIndex ==
                        WadManager::get()->getFlatTexture(m_game->m_skyFlatName).m_textureTableIndex) {
                    if (m_game->isRaven() && type == m_game->m_mtSkullPop) {
                        momx = momy = 0;
                        momz = -FRACUNIT;
                        return;
                    } else if (m_game->isHexen() && type == HEXEN_MT_HOLY_FX) {
                        explodeMissile();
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

                explodeMissile();
            } else { // whatever else it is, it is now standing still in (x,y)
                momx = momy = 0;
            }
        }
    } while (xmove || ymove);

    /* no friction for missiles or skulls ever, no friction when airborne */
    if (flags & (MF_MISSILE | MF_SKULLFLY)) {
        return;
    }

    if (z > floorz && !(flags2 & MF2_ONMOBJ) && !(flags & MF_FLY) && player && player &&
        m_game->m_mapInfoManager.air_control > 256) {
        momx = Fixed::mul(momx, m_game->m_mapInfoManager.air_friction);
        momy = Fixed::mul(momy, m_game->m_mapInfoManager.air_friction);

        player->playerMomx = Fixed::mul(player->playerMomx, m_game->m_mapInfoManager.air_friction);
        player->playerMomy = Fixed::mul(player->playerMomy, m_game->m_mapInfoManager.air_friction);
        return;
    }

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
         (player->mo != this && m_game->m_compLevel >= lxdoom_1_compatibility &&
          (m_game->m_comp[comp_voodooscroller] || !(intflags & MIF_SCROLLING))))) {
        // if in a walking frame, stop moving

        // killough 10/98:
        // Don't affect main player when voodoo dolls stop, except in old demos:

        if (player) {
            if (player->chickenTics) {
                if ((unsigned)(player->mo->state - m_game->m_states.data() - HERETIC_S_CHICPLAY_RUN1) < 4) {
                    player->mo->setState(HERETIC_S_CHICPLAY);
                }
            } else {
                if ((unsigned)(player->mo->state - m_game->m_states.data() -
                               m_game->m_playerClasses[player->pclass].m_runState) < 4) {
                    if (m_game->isRaven() || player->mo == this || m_game->m_compLevel >= lxdoom_1_compatibility) {
                        player->mo->setState((Statenum)m_game->m_playerClasses[player->pclass].m_normalState);
                    }
                }
            }
        }

        momx = momy = 0;

        /* killough 10/98: kill any bobbing momentum too (except in voodoo dolls)
        * cph - DEMOSYNC - needs compatibility check?
        */
        if (!m_game->isRaven() && player && player->mo == this) {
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
            } else if (m_game->isHexen() ? getFloorType() == FLOOR_ICE : m_game->isHeretic() ? special == 15 : false) {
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

            if (player && player->mo == this) { /* Not voodoo dolls */
                player->playerMomx = Fixed::mul(player->playerMomx, ORIG_FRICTION);
                player->playerMomy = Fixed::mul(player->playerMomy, ORIG_FRICTION);
            }
        }
    }
}

int Mobj::getFloorType() const {
    if (m_game->isHexen() && !floorpic.m_name.empty()) {
        return m_game->getTerrainType(floorpic.m_name);
    } else {
        return m_game->getTerrainType(subsector->sector->floorpic.m_name);
    }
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
        mo->startSound(heretic_sfx_gloop);
        return (FLOOR_WATER);
    }
    case FLOOR_LAVA: {
        m_game->m_playManager.spawnMobj(x, y, ONFLOORZ, HERETIC_MT_LAVASPLASH);
        auto mo = m_game->m_playManager.spawnMobj(x, y, ONFLOORZ, HERETIC_MT_LAVASMOKE);
        mo->momz = FRACUNIT + (m_game->m_rng.random(pr_heretic) << 7);
        mo->startSound(heretic_sfx_burn);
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
                    if (std::abs(momz) <= info->m_mass * (gravity * 4 / 256)) momz = 0;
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

                if (flags & MF_FLOAT && isSentient()) goto floater;

                return;
            }
        } else {
            if (!(flags & MF_NOGRAVITY)) /* free-fall under gravity */
                momz -= info->m_mass * (gravity / 256);

            if (flags & MF_FLOAT && isSentient()) goto floater;
            return;
        }

        /* came to a stop */
        momz = 0;

        if (flags & MF_MISSILE) {
            if (map.m_ceilingLine && map.m_ceilingLine->backsector &&
                map.m_ceilingLine->backsector->ceilingpic.m_name == m_game->m_skyFlatName &&
                z > map.m_ceilingLine->backsector->ceilingheight)
                m_game->m_playManager.removeMobj(ref(this)); /* don't explode on skies */
            else
                explodeMissile();
        }

        if (flags & MF_FLOAT && isSentient()) goto floater;
        return;
    }

    /* killough 8/9/98: end bouncing object code */

    // check for smooth step up

    if (player && //e6y: restoring original visual behaviour for demo_compatibility
        (m_game->hasDemoCompatibility() || player->mo == this) && // killough 5/12/98: exclude voodoo dolls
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
                    explodeMissile();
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

        if (m_game->isHexen()) z = floorz;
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
                if (!m_game->isHeretic() && player) player->jumpTics = 7;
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
                    (m_game->hasDemoCompatibility() || player->mo == this) && momz < -gravity * 8 &&
                    !(flags2 & MF2_FLY)) {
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
                            m_game->m_map.noiseAlert(this, this);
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
                    else if (m_game->m_comp[comp_sound] || (health > 0)) { /* cph - prevent "oof" when dead */
                        startSound(sfx_oof);
                    }
                } else if (m_game->isHexen() && type >= HEXEN_MT_POTTERY1 && type <= HEXEN_MT_POTTERY3) {
                    dealDamage(nullptr, nullptr, 25);
                }
            }
            momz = 0;
        }
        if (!m_game->isHexen()) z = floorz;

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
            explodeMissile();
            return;
        }
    } else if (flags2 & MF2_LOGRAV) {
        if (momz == 0)
            momz = -(gravity >> 3) * 2;
        else
            momz -= gravity >> 3;
    } else if (!(flags & MF_NOGRAVITY)) {
        if (momz == 0) momz = -gravity;
        momz -= gravity;
    }

    if (z + height > ceilingz) {
        /* cph 2001/04/15 -
     * Lost souls were meant to bounce off of ceilings;
     *  new comp_soul compatibility option added
     */
        if (!m_game->m_comp[comp_soul] && flags & MF_SKULLFLY) momz = -momz; // the skull slammed into something

        // hit the ceiling

        if (momz > 0) momz = 0;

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
        if (m_game->m_comp[comp_soul] && flags & MF_SKULLFLY) momz = -momz; // the skull slammed into something

        if ((flags & MF_MISSILE) && (m_game->isHexen() || !(flags & MF_NOCLIP))) {
            if (m_game->isHexen() && type == HEXEN_MT_LIGHTNING_CEILING) {
                return;
            }
            if (m_game->isRaven() && subsector->sector->ceilingpic.m_name == m_game->m_skyFlatName) {
                if (type == m_game->m_mtSkullPop) {
                    momx = momy = 0;
                    momz = -FRACUNIT;
                } else if (type == HEXEN_MT_HOLY_FX) {
                    explodeMissile();
                } else {
                    m_game->m_playManager.removeMobj(ref(this));
                }
                return;
            }
            explodeMissile();
            return;
        }
    }
}

void Mobj::think() {
    thinkInternal();
    updateGpuData();
}

void Mobj::thinkInternal() {
    // killough 11/98:
    // removed old code which looked at target references
    // (we use pointer reference counting now)

    // TODO
    // if (type == MT_MUSICSOURCE) {
    //     MusInfoThinker(mobj);
    //     return;
    // }

    PrevX = x;
    PrevY = y;
    PrevZ = z;

    auto& map = m_game->m_map;
    Player* player = this->player;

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

    if (m_game->m_mapFormat->mobjInSpecialSector(this)) return;

    // cycle through states,
    // calling action functions at transitions
    if (tics != -1) {
        tics--;

        // you can cycle through multiple states in a tic

        // raven's cycle code is only here (i.e., not in every call to P_SetMobjState)
        // not sure about ramifications of moving loop inside all state calls
        if (m_game->isRaven()) {
            while (!tics) {
                if (!setState(state->m_nextState)) return; // freed itself
            }
        } else if (!tics && !setState(state->m_nextState)) {
            return; // freed itself
        }
    } else {
        // check for nightmare respawn

        if (!(flags & MF_COUNTKILL)) return;

        if (!m_game->m_skillInfo->respawn_time) return;

        movecount++;

        if (movecount < m_game->m_skillInfo->respawn_time * 35) return;

        if (m_game->m_playManager.m_levelTime & 31) return;

        if (m_game->m_rng.random(pr_respawn) > 4) return;

        nightmareRespawn();
    }
}

// Certain functions assume that a mobj_t pointer is non-NULL,
// causing a crash in some situations where it is NULL.  Vanilla
// Doom did not crash because of the lack of proper memory
// protection. This function substitutes NULL pointers for
// pointers to a dummy mobj, to avoid a crash.
std::shared_ptr<Mobj> Mobj::substNullMobj(std::shared_ptr<Mobj> mobj, Game* game) {
    if (mobj == nullptr) {
        static std::shared_ptr<Mobj> dummy_mobj = std::make_shared<Mobj>(game);

        dummy_mobj->x = 0;
        dummy_mobj->y = 0;
        dummy_mobj->z = 0;
        dummy_mobj->flags = 0;

        mobj = dummy_mobj;
    }

    return mobj;
}

bool Mobj::isVisible(Mobj* mo, bool allAround) {
    if (!allAround) {
        Angle an = m_game->pointToAngle2(x, y, mo->x, mo->y) - angle;
        if (an > ANG90 && an < ANG270 && approxDistance(mo->x - x, mo->y - y) > WAKEUPRANGE) return false;
    }
    return m_game->m_map.checkSight(this, mo);
}

bool Mobj::lookForPlayers(bool allAround) {
    int stop, stopc, c;
    std::array<bool, MAX_MAXPLAYERS> unseen{0};

    auto& players = m_game->m_players;
    auto& pinfo = m_game->m_playerInfo;

    // if (raven)
    //     return Raven_P_LookForPlayers(actor, allaround);

    if (flags & MF_FRIEND) { // killough 9/9/98: friendly monsters go about players differently
        int anyone;

        // Go back to a player, no matter whether it's visible or not
        for (anyone = 0; anyone <= 1; anyone++)
            for (c = 0; c < m_game->m_maxPlayers; c++)
                if (pinfo[c].m_inGame && players[c].playerstate == PST_LIVE &&
                    (anyone || isVisible(players[c].mo.get(), allAround))) {
                    target = players[c].mo;

                    // killough 12/98:
                    // get out of refiring loop, to avoid hitting player accidentally

                    if (info->m_missilestate) {
                        setState((Statenum)info->m_seestate);
                        flags &= ~MF_JUSTHIT;
                    }

                    return true;
                }

        return false;
    }

    // Change mask of 3 to (g_maxplayers-1) -- killough 2/15/98:
    stop = (lastlook - 1) & (m_game->m_maxPlayers - 1);

    c = 0;

    stopc = !m_game->hasMBFFeatures() && !m_game->hasDemoCompatibility() && m_game->m_monstersRemember
        ? m_game->m_maxPlayers
        : 2; // killough 9/9/98

    for (;; lastlook = (lastlook + 1) & (m_game->m_maxPlayers - 1)) {
        if (!pinfo[lastlook].m_inGame) continue;

        // killough 2/15/98, 9/9/98:
        if (c++ == stopc || lastlook == stop) // done looking
        {
            // e6y
            // Fixed Boom incompatibilities. The following code was missed.
            // There are no more desyncs on Donce's demos on horror.wad

            // Use last known enemy if no players sighted -- killough 2/15/98:
            if (!m_game->hasMBFFeatures() && !m_game->hasDemoCompatibility() && m_game->m_monstersRemember) {
                if (lastenemy && lastenemy->health > 0) {
                    target = lastenemy;
                    lastenemy = nullptr;
                    return true;
                }
            }

            return false;
        }

        auto& player = players[lastlook];

        if (player.cheats & CF_NOTARGET) continue; // no target

        if (player.playerHealth <= 0) continue; // dead

        if (unseen[lastlook] || !isVisible(player.mo.get(), allAround)) {
            unseen[lastlook] = true;
            continue;
        }

        target = player.mo;

        /* killough 9/9/98: give monsters a threshold towards getting players
       * (we don't want it to be too easy for a player with dogs :)
       */
        if (!m_game->m_comp[comp_pursuit]) threshold = 60;

        return true;
    }
}

bool Mobj::lookForMonsters(bool allAround) {
    if (m_game->hasDemoCompatibility()) return false;

    if (lastenemy && lastenemy->health > 0 && m_game->m_monstersRemember &&
        !(lastenemy->flags & flags & MF_FRIEND)) // not friends
    {
        target = lastenemy;
        lastenemy = nullptr;
        return true;
    }

    /* Old demos do not support monster-seeking bots */
    if (!m_game->hasMBFFeatures()) return false;

    // Search the threaded list corresponding to this object's potential targets
    auto& list = m_game->m_playManager.m_thinkers[flags & MF_FRIEND ? th_enemies : th_friends];

    // Search for new enemy

    auto& map = m_game->m_map;

    if (!list.empty()) // Empty list? bail out early
    {
        int x = map.getSafeBlockX(this->x - map.m_blockmap.m_xOrigin);
        int y = map.getSafeBlockY(this->y - map.m_blockmap.m_yOrigin);
        int d;

        map.m_currentActor = this;
        map.m_currentAllAround = allAround;

        // There is a bug in cl11+ that causes the player to get added
        //   to the monster friend list when damaged to below 50% health.
        // This causes all monsters to believe friend monsters exist.
        // The search algorithm is expensive and massively so on maps with many monsters.
        // We still need to match rng calls for demo sync, but PIT_FindTarget is a no op.
        // if (((mobj_t*)cap->cnext)->player && cap->cnext == cap->cprev) {
        if (cast<Mobj>(list.front())->player && list.front() == list.back()) {
            m_game->m_rng.random(pr_friends);
            return false;
        }

        // Search first in the immediate vicinity.

        if (!map.blockThingsIterator(x, y, [&](Mobj* m) { return map.ITFindTarget(m); })) return true;

        for (d = 1; d < 5; d++) {
            int i = 1 - d;
            do
                if (!map.blockThingsIterator(x + i, y - d, [&](Mobj* m) { return map.ITFindTarget(m); }) ||
                    !map.blockThingsIterator(x + i, y + d, [&](Mobj* m) { return map.ITFindTarget(m); }))
                    return true;
            while (++i < d);

            do
                if (!map.blockThingsIterator(x - d, y + i, [&](Mobj* m) { return map.ITFindTarget(m); }) ||
                    !map.blockThingsIterator(x + d, y + i, [&](Mobj* m) { return map.ITFindTarget(m); }))
                    return true;
            while (--i + d >= 0);
        }

        { // Random number of monsters, to prevent patterns from forming
            int n = (m_game->m_rng.random(pr_friends) & 31) + 15;
            const int searchedCount = n;

            for (auto& th : list) {
                if (--n < 0) {
                    // Only a subset of the monsters were searched. Move all of
                    // the ones which were searched so far, to the end of the list.

                    std::rotate(list.begin(), list.begin() + searchedCount, list.end()); // TODO is this correct
                    break;
                } else if (!map.ITFindTarget((Mobj*)th.get())) // If target sighted
                    return true;
            }
        }
    }

    return false; // No monster found
}

bool Mobj::lookForTargets(bool allAround) {
    return flags & MF_FRIEND ? lookForMonsters(allAround) || lookForPlayers(allAround)
                             : lookForPlayers(allAround) || lookForMonsters(allAround);
}

void Mobj::scream(Mobj& actor) {
    int sound;

    // if (heretic)
    //     return Heretic_A_Scream(actor);
    // if (hexen)
    //     return Hexen_A_Scream(actor);

    switch (actor.info->m_deathsound) {
    case 0:
        return;

    case sfx_podth1:
    case sfx_podth2:
    case sfx_podth3:
        sound = sfx_podth1 + actor.m_game->m_rng.random(pr_scream) % 3;
        break;

    case sfx_bgdth1:
    case sfx_bgdth2:
        sound = sfx_bgdth1 + actor.m_game->m_rng.random(pr_scream) % 2;
        break;

    default:
        sound = actor.info->m_deathsound;
        break;
    }

    // Check for bosses.
    if (actor.flags2 & (MF2_BOSS | MF2_FULLVOLSOUNDS))
        actor.m_game->startVoidSound(sound); // full volume
    else
        actor.startSound(sound);
}

void Mobj::xScream(Mobj& actor) {
    actor.startSound(sfx_slop);
}

void Mobj::pain(Mobj& mobj) {
    if (mobj.info->m_painsound) mobj.startSound(mobj.info->m_painsound);
}

void Mobj::fall(Mobj& mobj) {
    mobj.flags &= ~MF_SOLID;
}

void Mobj::faceTarget(Mobj& actor) {
    if (!actor.target) return;
    Game* game = actor.getGame();

    actor.flags &= ~MF_AMBUSH;
    actor.angle = game->pointToAngle2(actor.x, actor.y, actor.target->x, actor.target->y);
    if (actor.target->flags & MF_SHADOW) { // killough 5/5/98: remove dependence on order of evaluation:
        int t = game->m_rng.random(pr_facetarget);
        actor.angle.m_value += (t - game->m_rng.random(pr_facetarget)) << 21;
    }
}

Fixed Mobj::avoidDropoff() {
    auto& map = m_game->m_map;

    int yh = map.getSafeBlockY((map.m_tmBbox.m_box[BOXTOP] = y + radius) - map.m_blockmap.m_yOrigin);
    int yl = map.getSafeBlockY((map.m_tmBbox.m_box[BOXBOTTOM] = y - radius) - map.m_blockmap.m_yOrigin);
    int xh = map.getSafeBlockX((map.m_tmBbox.m_box[BOXRIGHT] = x + radius) - map.m_blockmap.m_xOrigin);
    int xl = map.getSafeBlockX((map.m_tmBbox.m_box[BOXLEFT] = x - radius) - map.m_blockmap.m_xOrigin);
    int bx, by;

    floorz = z; // remember floor height

    map.m_dropoffDeltaX = map.m_dropoffDeltaY = 0;

    // check lines

    validcount++;
    for (bx = xl; bx <= xh; bx++) {
        for (by = yl; by <= yh; by++) {
            map.blockLinesIterator(bx, by, [&](Linedef& l) { return map.ITAvoidDropoff(l); }); // all contacted lines
        }
    }

    return map.m_dropoffDeltaX | map.m_dropoffDeltaY; // Non-zero if movement prescribed
}

bool Mobj::isOnLift() const {
    const Sector* sec = subsector->sector;
    const int* l;

    // Short-circuit: it's on a lift which is active.
    // if (sec->m_floordata && ((thinker_t*)sec->floordata)->function == T_PlatRaise) {
    if (auto plat = dyn_cast_n<Plat>(sec->m_floordata)) {
        if (plat->status != in_stasis) return true;
    }

    // Check to see if it's in a sector which can be activated as a lift.
    if (sec->tag)
        for (Linedef* line : m_game->m_map.getLinesForTag(sec->tag)) {
            switch (line->special) {
            case 10:
            case 14:
            case 15:
            case 20:
            case 21:
            case 22:
            case 47:
            case 53:
            case 62:
            case 66:
            case 67:
            case 68:
            case 87:
            case 88:
            case 95:
            case 120:
            case 121:
            case 122:
            case 123:
            case 143:
            case 162:
            case 163:
            case 181:
            case 182:
            case 144:
            case 148:
            case 149:
            case 211:
            case 227:
            case 228:
            case 231:
            case 232:
            case 235:
            case 236:
                return true;
            }
        }
    return false;
}

int Mobj::isUnderDamage() const {
    const SecNode* seclist;
    int dir = 0;
    for (seclist = this->touching_sectorlist; seclist; seclist = seclist->m_tnext)
        if (auto cl = dyn_cast<Ceiling>(seclist->m_sector->m_ceilingdata)) dir |= cl->direction;
    return dir;
}

enum DirType : int {
    DI_EAST,
    DI_NORTHEAST,
    DI_NORTH,
    DI_NORTHWEST,
    DI_WEST,
    DI_SOUTHWEST,
    DI_SOUTH,
    DI_SOUTHEAST,
    DI_NODIR,
    NUMDIRS
};

static std::array<Fixed, 8> xspeed = {FRACUNIT, 47000, 0, -47000, -FRACUNIT, -47000, 0, 47000};
static std::array<Fixed, 8> yspeed = {0, 47000, FRACUNIT, 47000, 0, -47000, -FRACUNIT, -47000};

bool Mobj::move(bool dropoff) {
    Fixed tryx, tryy, deltax, deltay, origx, origy;
    bool try_ok;
    int movefactor = ORIG_FRICTION_FACTOR; // killough 10/98
    int friction = ORIG_FRICTION;
    int speed;

    auto& map = m_game->m_map;

    if (flags2 & MF2_BLASTED) return true;
    if (movedir == DI_NODIR) return false;

    // #ifdef RANGECHECK
    //     if ((unsigned)actor->movedir >= 8)
    //         I_Error("P_Move: Weird actor->movedir!");
    // #endif

    // killough 10/98: make monsters get affected by ice and sludge too:

    if (m_game->m_monsterFriction) movefactor = map.getMoveFactor(this, &friction);

    speed = info->m_speed;

    if (friction < ORIG_FRICTION && // sludge
        !(speed = ((ORIG_FRICTION_FACTOR - (ORIG_FRICTION_FACTOR - movefactor) / 2) * speed) / ORIG_FRICTION_FACTOR))
        speed = 1; // always give the monster a little bit of speed

    tryx = (origx = x) + (deltax = speed * xspeed[movedir]);
    tryy = (origy = y) + (deltay = speed * yspeed[movedir]);

    try_ok = map.tryMove(this, tryx, tryy, dropoff);

    // killough 10/98:
    // Let normal momentum carry them, instead of steptoeing them across ice.

    if (try_ok && friction > ORIG_FRICTION) {
        x = origx;
        y = origy;
        movefactor *= FRACUNIT / ORIG_FRICTION_FACTOR / 4;
        momx += Fixed::mul(deltax, movefactor);
        momy += Fixed::mul(deltay, movefactor);
    }

    // [RH] If a walking monster is no longer on the floor, move it down
    // to the floor if it is within MaxStepHeight, presuming that it is
    // actually walking down a step.
    if (try_ok && m_game->m_mapFormat->zdoom && z > floorz && z <= floorz + (24 << FRACBITS) &&
        !(flags & MF_NOGRAVITY) && !(flags2 & MF2_ONMOBJ)) {
        Fixed saved_z = z;

        z = floorz;

        // Make sure that there isn't some other actor between us and
        // the floor we could get stuck in. The old code did not do this.
        if (!map.checkPosition(this, x, y)) {
            z = saved_z;
        }
    }

    if (!try_ok) { // open any specials
        int good;

        if (flags & MF_FLOAT && map.m_floatOk) {
            if (z < map.m_tmFloorZ) // must adjust height
                z += FLOATSPEED;
            else
                z -= FLOATSPEED;

            flags |= MF_INFLOAT;

            return true;
        }

        if (map.m_specHits.empty()) return false;

        movedir = DI_NODIR;

        /* if the special is not a door that can be opened, return false
        *
        * killough 8/9/98: this is what caused monsters to get stuck in
        * doortracks, because it thought that the monster freed itself
        * by opening a door, even if it was moving towards the doortrack,
        * and not the door itself.
        *
        * killough 9/9/98: If a line blocking the monster is activated,
        * return true 90% of the time. If a line blocking the monster is
        * not activated, but some other line is, return false 90% of the
        * time. A bit of randomness is needed to ensure it's free from
        * lockups, but for most cases, it returns the correct result.
        *
        * Do NOT simply return false 1/4th of the time (causes monsters to
        * back out when they shouldn't, and creates secondary stickiness).
        */

        int numspechit = map.m_specHits.size();
        for (good = false; numspechit--;)
            if (m_game->m_playManager.useSpecialLine(this, map.m_specHits[numspechit], 0, false))
                good |= map.m_specHits[numspechit] == map.m_blockLine ? 1 : 2;

        map.m_specHits.clear();

        if (m_game->isRaven()) return good > 0;

        /* cph - compatibility maze here
        * Boom v2.01 and orig. Doom return "good"
        * Boom v2.02 and LxDoom return good && (P_Random(pr_trywalk)&3)
        * MBF plays even more games
        */
        if (!good || m_game->m_comp[comp_doorstuck]) return good;
        if (!m_game->hasMBFFeatures())
            return (m_game->m_rng.random(pr_trywalk) & 3); /* jff 8/13/98 */
        else /* finally, MBF code */
            return ((m_game->m_rng.random(pr_opendoor) >= 230) ^ (good & 1));
    } else
        flags &= ~MF_INFLOAT;

    /* killough 11/98: fall more slowly, under gravity, if felldown==true */
    if (!m_game->m_mapFormat->zdoom && !(flags & MF_FLOAT) && (!map.m_fellDown || !m_game->hasMBFFeatures())) {
        if (m_game->isRaven() && z > floorz) {
            hitFloor();
        }
        z = floorz;
    }

    return true;
}

bool Mobj::smartMove() {
    Mobj* target = target;
    int on_lift, dropoff = false, under_damage;
    int tmp_monster_avoid_hazards =
        (m_game->m_prboomComp[PC_MONSTER_AVOID_HAZARDS].state
             ? true
             : (m_game->hasDemoCompatibility() ? false : m_game->m_monsterAvoidHazards)); //e6y

    /* killough 9/12/98: Stay on a lift if target is on one */
    on_lift = !m_game->m_comp[comp_staylift] && target && target->health > 0 &&
        target->subsector->sector->tag == subsector->sector->tag && isOnLift();

    under_damage = tmp_monster_avoid_hazards && isUnderDamage(); //e6y

    // killough 10/98: allow dogs to drop off of taller ledges sometimes.
    // dropoff==1 means always allow it, dropoff==2 means only up to 128 high,
    // and only if the target is immediately on the other side of the line.

    // haleyjd: allow all friends of HelperType to also jump down

    if ((type == MT_DOGS || (type == (m_game->m_dehManager.getHelperThing() - 1) && flags & MF_FRIEND)) && target &&
        m_game->m_dogJumping && !((target->flags ^ flags) & MF_FRIEND) &&
        approxDistance(x - target->x, y - target->y) < FRACUNIT * 144 && m_game->m_rng.random(pr_dropoff) < 235)
        dropoff = 2;

    if (!move(dropoff)) return false;

    // killough 9/9/98: avoid crushing ceilings or other damaging areas
    if ((on_lift && m_game->m_rng.random(pr_stayonlift) < 230 && // Stay on lift
         !isOnLift()) ||
        (tmp_monster_avoid_hazards && !under_damage && //e6y  // Get away from damage
         (under_damage = isUnderDamage()) && (under_damage < 0 || m_game->m_rng.random(pr_avoidcrush) < 200)))
        movedir = DI_NODIR; // avoid the area (most of the time anyway)

    return true;
}

//
// TryWalk
// Attempts to move actor on
// in its current (ob->moveangle) direction.
// If blocked by either a wall or an actor
// returns FALSE
// If move is either clear or blocked only by a door,
// returns TRUE and sets...
// If a door is in the way,
// an OpenDoor call is made to start it opening.
//

// HERETIC_NOTE: Quite sure P_SmartMove == P_Move for heretic
bool Mobj::tryWalk() {
    if (!smartMove()) return false;
    movecount = m_game->m_rng.random(pr_trywalk) & 15;
    return true;
}

void Mobj::doNewChaseDir(Fixed deltax, Fixed deltay) {
    int xdir, ydir, tdir;
    int olddir = movedir;
    int turnaround = olddir;

    if (turnaround != DI_NODIR) // find reverse direction
        turnaround ^= 4;

    xdir = deltax > 10 * FRACUNIT ? DI_EAST : deltax < -10 * FRACUNIT ? DI_WEST : DI_NODIR;

    ydir = deltay < -10 * FRACUNIT ? DI_SOUTH : deltay > 10 * FRACUNIT ? DI_NORTH : DI_NODIR;

    // try direct route
    if (xdir != DI_NODIR && ydir != DI_NODIR &&
        turnaround !=
            (movedir = deltay < 0 ? deltax > 0 ? DI_SOUTHEAST : DI_SOUTHWEST
                 : deltax > 0     ? DI_NORTHEAST
                                  : DI_NORTHWEST) &&
        tryWalk())
        return;

    // try other directions
    if (m_game->m_rng.random(pr_newchase) > 200 || std::abs(deltay) > std::abs(deltax))
        tdir = xdir, xdir = ydir, ydir = tdir;

    if ((xdir == turnaround ? xdir = DI_NODIR : xdir) != DI_NODIR && (movedir = xdir, tryWalk()))
        return; // either moved forward or attacked

    if ((ydir == turnaround ? ydir = DI_NODIR : ydir) != DI_NODIR && (movedir = ydir, tryWalk())) return;

    // there is no direct path to the player, so pick another direction.
    if (olddir != DI_NODIR && (movedir = olddir, tryWalk())) return;

    // randomly determine direction of search
    if (m_game->m_rng.random(pr_newchasedir) & 1) {
        for (tdir = DI_EAST; tdir <= DI_SOUTHEAST; tdir++)
            if (tdir != turnaround && (movedir = tdir, tryWalk())) return;
    } else
        for (tdir = DI_SOUTHEAST; tdir != DI_EAST - 1; tdir--)
            if (tdir != turnaround && (movedir = tdir, tryWalk())) return;

    if ((movedir = turnaround) != DI_NODIR && !tryWalk()) movedir = DI_NODIR;
}

bool Mobj::checkRange(Fixed range) {
    Mobj* pl = target.get();

    return // killough 7/18/98: friendly monsters don't attack other friends
        pl && !(flags & pl->flags & MF_FRIEND) && approxDistance(pl->x - x, pl->y - y) < range &&
        m_game->m_map.checkSight(this, target.get()) &&
        ( // finite height!
            !(m_game->isRaven() || m_game->m_mapInfoManager.flags & MI_PASSOVER) ||
            (pl->z <= z + height && z <= pl->z + pl->height));
}

bool Mobj::checkMeleeRange() {
    if (subsector->sector->flags & SECF_NOATTACK) return false;

    int range = info->m_meleerange;

    if (m_game->m_compLevel != doom_12_compatibility) range += target->info->m_radius - 20 * FRACUNIT;

    return checkRange(range);
}

bool Mobj::hitFriend() {
    auto& map = m_game->m_map;
    return flags & MF_FRIEND && target &&
        (map.aimLineAttack(
             this, m_game->pointToAngle2(x, y, target->x, target->y), approxDistance(x - target->x, y - target->y), 0),
         map.m_lineTarget) &&
        map.m_lineTarget != target.get() && !((map.m_lineTarget->flags ^ flags) & MF_FRIEND);
}

bool Mobj::checkMissileRange() {
    if (subsector->sector->flags & SECF_NOATTACK) return false;

    auto& map = m_game->m_map;

    if (!map.checkSight(this, target.get())) return false;

    if (flags & MF_JUSTHIT) { // the target just hit the enemy, so fight back!
        flags &= ~MF_JUSTHIT;

        /* killough 7/18/98: no friendly fire at corpses
        * killough 11/98: prevent too much infighting among friends
        * cph - yikes, talk about fitting everything on one line... */

        return !(flags & MF_FRIEND) ||
            (target->health > 0 &&
             (!(target->flags & MF_FRIEND) ||
              (target->player ? m_game->m_monsterInfighting || m_game->m_rng.random(pr_defect) > 128
                              : !(target->flags & MF_JUSTHIT) && m_game->m_rng.random(pr_defect) > 128)));
    }

    /* killough 7/18/98: friendly monsters don't attack other friendly
   * monsters or players (except when attacked, and then only once)
   */
    if (flags & target->flags & MF_FRIEND) return false;

    if (reactiontime) return false; // do not attack yet

    // OPTIMIZE: get this from a global checksight
    Fixed dist = approxDistance(x - target->x, y - target->y) - 64 * FRACUNIT;

    if (!info->m_meleestate) dist -= 128 * FRACUNIT; // no melee attack, so fire more

    dist.m_value >>= FRACBITS;

    if (flags2 & MF2_SHORTMRANGE)
        if (dist > 14 * 64) return false; // too far away

    if (flags2 & MF2_LONGMELEE) {
        if (dist < 196) return false; // close for fist attack
    }

    if (flags2 & MF2_RANGEHALF) dist.m_value >>= 1;

    if (dist > 200) dist = 200;

    if (flags2 & MF2_HIGHERMPROB && dist > 160) dist = 160;

    if (m_game->m_rng.random(pr_missrange) < dist) return false;

    if (hitFriend()) return false;

    return true;
}

bool Mobj::helpFriend() {
    // If less than 33% health, self-preservation rules
    if (health * 3 < getSpawnHealth()) return false;

    auto& map = m_game->m_map;

    map.m_currentActor = this;
    map.m_currentAllAround = true;

    // Possibly help a friend under 50% health
    auto& list = m_game->m_playManager.m_thinkers[flags & MF_FRIEND ? th_friends : th_enemies];

    for (size_t i = 0; i < list.size(); i++) {
        auto& thinker = list[i];
        Mobj* mo = (Mobj*)thinker.get();
        if (mo->health * 2 >= mo->getSpawnHealth()) {
            if (m_game->m_rng.random(pr_helpfriend) < 180) break;
        } else if (mo->flags & MF_JUSTHIT && mo->target && mo->target != target &&
                   !map.ITFindTarget(mo->target.get())) {
            // Ignore any attacking monsters, while searching for friend
            threshold = BASETHRESHOLD;
            return true;
        }
    }

    return false;
}

void Mobj::newChaseDir() {
    Mobj* target = this->target.get();
    Player* targetPlayer = target->player;
    Fixed deltax = target->x - x;
    Fixed deltay = target->y - y;

    // killough 8/8/98: sometimes move away from target, keeping distance
    //
    // 1) Stay a certain distance away from a friend, to avoid being in their way
    // 2) Take advantage over an enemy without missiles, by keeping distance

    strafecount = 0;

    if (m_game->hasMBFFeatures()) {
        if (floorz - dropoffz > FRACUNIT * 24 && z <= floorz && !(flags & (MF_DROPOFF | MF_FLOAT)) &&
            !m_game->m_comp[comp_dropoff] && avoidDropoff()) /* Move away from dropoff */
        {
            doNewChaseDir(m_game->m_map.m_dropoffDeltaX, m_game->m_map.m_dropoffDeltaY);

            // If moving away from dropoff, set movecount to 1 so that
            // small steps are taken to get monster away from dropoff.

            movecount = 1;
            return;
        } else {
            Fixed dist = approxDistance(deltax, deltay);

            // Move away from friends when too close, except
            // in certain situations (e.g. a crowded lift)

            if (flags & target->flags & MF_FRIEND && m_game->m_distFriend << FRACBITS > dist && !target->isOnLift() &&
                !isUnderDamage()) {
                deltax = -deltax, deltay = -deltay;
            } else if (target->health > 0 && (flags ^ target->flags) & MF_FRIEND) { // Live enemy target
                if (m_game->m_monsterBacking && info->m_missilestate && type != MT_SKULL &&
                    ((!target->info->m_missilestate && dist < target->info->m_meleerange * 2) ||
                     (targetPlayer && dist < targetPlayer->mo->info->m_meleerange * 3 &&
                      m_game->m_weaponInfo[targetPlayer->readyweapon].flags &
                          WPF_FLEEMELEE))) { // Back away from melee attacker
                    strafecount = m_game->m_rng.random(pr_enemystrafe) & 15;
                    deltax = -deltax, deltay = -deltay;
                }
            }
        }
    }

    doNewChaseDir(deltax, deltay);

    // If strafing, set movecount to strafecount so that old Doom
    // logic still works the same, except in the strafing part

    if (strafecount) movecount = strafecount;
}

void Mobj::chase(Mobj& actor) {
    Game* game = actor.m_game;

    if (actor.reactiontime) actor.reactiontime--;

    if (actor.threshold) { /* modify target threshold */
        if (game->m_compLevel == doom_12_compatibility) {
            actor.threshold--;
        } else {
            if (!actor.target || actor.target->health <= 0)
                actor.threshold = 0;
            else
                actor.threshold--;
        }
    }

    if (game->isRaven() && game->m_skillInfo->flags & SI_FAST_MONSTERS) { // Monsters move faster in nightmare mode
        actor.tics -= actor.tics / 2;
        if (actor.tics < 3) {
            actor.tics = 3;
        }
    }

    /* turn towards movement direction if not there yet
   * killough 9/7/98: keep facing towards target if strafing or backing out
   */

    if (actor.strafecount)
        faceTarget(actor);
    else if (actor.movedir < 8) {
        int delta = (actor.angle.m_value &= (7 << 29)) - (actor.movedir << 29);
        if (delta > 0)
            actor.angle.m_value -= ANG90 / 2;
        else if (delta < 0)
            actor.angle.m_value += ANG90 / 2;
    }

    if (!actor.target || !(actor.target->flags & MF_SHOOTABLE)) {
        if (!actor.lookForTargets(true)) // look for a new target
            actor.setState((Statenum)actor.info->m_spawnstate); // no new target
        return;
    }

    // do not attack twice in a row
    if (actor.flags & MF_JUSTATTACKED) {
        actor.flags &= ~MF_JUSTATTACKED;
        if (!(game->m_skillInfo->flags & SI_FAST_MONSTERS)) actor.newChaseDir();
        return;
    }

    // check for melee attack
    if (actor.info->m_meleestate && actor.checkMeleeRange()) {
        if (actor.info->m_attacksound) actor.startSound(actor.info->m_attacksound);
        actor.setState((Statenum)actor.info->m_meleestate);
        /* killough 8/98: remember an attack
    * cph - DEMOSYNC? */
        if (!actor.info->m_missilestate && !game->isRaven()) actor.flags |= MF_JUSTHIT;
        return;
    }

    // check for missile attack
    if (actor.info->m_missilestate)
        if (!(!(game->m_skillInfo->flags & SI_FAST_MONSTERS) && actor.movecount))
            if (actor.checkMissileRange()) {
                actor.setState((Statenum)actor.info->m_missilestate);
                actor.flags |= MF_JUSTATTACKED;
                return;
            }

    if (!actor.threshold) {
        if (!game->hasMBFFeatures()) { /* killough 9/9/98: for backward demo compatibility */
            if (game->m_netGame && !game->m_map.checkSight(&actor, actor.target.get()) && actor.lookForPlayers(true))
                return;
        }
        /* killough 7/18/98, 9/9/98: new monster AI */
        else if (game->m_helpFriends && actor.helpFriend())
            return; /* killough 9/8/98: Help friends in need */
        /* Look for new targets if current one is bad or is out of view */
        else if (actor.pursuecount)
            actor.pursuecount--;
        else {
            /* Our pursuit time has expired. We're going to think about
       * changing targets */
            actor.pursuecount = BASETHRESHOLD;

            // look for new target, unless conditions are met
            if (!(actor.target && // have a target
                  actor.target->health > 0 && // and the target is alive
                  ((game->m_comp[comp_pursuit] && !game->m_netGame) || // and using old pursuit behaviour
                   (( // or the target is not friendly
                        (actor.target->flags ^ actor.flags) & MF_FRIEND ||
                        (!(actor.flags & MF_FRIEND) && game->m_monsterInfighting)) &&
                    game->m_map.checkSight(&actor, actor.target.get()) // and we can see it
                    ))) &&
                actor.lookForTargets(true))
                return;

            /* (Current target was good, or no new target was found.)
       *
       * If monster is a missile-less friend, give up pursuit and
       * return to player, if no attacks have occurred recently.
       */

            if (!actor.info->m_missilestate && actor.flags & MF_FRIEND) {
                if (actor.flags & MF_JUSTHIT) /* if recent action, */
                    actor.flags &= ~MF_JUSTHIT; /* keep fighting */
                else if (actor.lookForPlayers(true)) /* else return to player */
                    return;
            }
        }
    }

    if (actor.strafecount) actor.strafecount--;

    // chase towards player
    if (--actor.movecount < 0 || !actor.smartMove()) actor.newChaseDir();

    // make active sound
    if (actor.info->m_activesound && game->m_rng.random(pr_see) < 3) {
        if (game->isHeretic() && actor.type == HERETIC_MT_WIZARD && game->m_rng.random(pr_heretic) < 128) {
            // S_StartMobjSound(actor, actor.info->m_seesound); TODO sound
        } else if (game->isHeretic() && actor.type == HERETIC_MT_SORCERER2) {
            // S_StartVoidSound(actor.info->m_activesound);
        } else if (game->isHexen() && actor.type == HEXEN_MT_BISHOP && game->m_rng.random(pr_hexen) < 128) {
            // S_StartMobjSound(actor, actor.info->m_seesound);
        } else if (game->isHexen() && actor.type == HEXEN_MT_PIG) {
            // S_StartMobjSound(actor, hexen_sfx_pig_active1 + (game->m_rng.random(pr_hexen) & 1));
        } else if (game->isHexen() && actor.flags2 & MF2_BOSS) {
            // S_StartVoidSound(actor.info->m_activesound);
        } else {
            actor.startSound(actor.info->m_activesound);
        }
    }
}

void Mobj::look(Mobj& actor) {
    Mobj* targ = actor.subsector->sector->soundtarget;
    actor.threshold = 0; // any shot will wake up
    Game* game = actor.m_game;

    if (targ && targ->player && (targ->player->cheats & CF_NOTARGET)) return;

    /* killough 7/18/98:
    * Friendly monsters go after other monsters first, but
    * also return to player, without attacking them, if they
    * cannot find any targets. A marine's best friend :)
    */
    actor.pursuecount = 0;

    if (!(actor.flags & MF_FRIEND && actor.lookForTargets(false)) &&
        !((targ = actor.subsector->sector->soundtarget) && targ->flags & MF_SHOOTABLE &&
          ((actor.target = Mobj::ref(targ)), !(actor.flags & MF_AMBUSH) || game->m_map.checkSight(&actor, targ))) &&
        (actor.flags & MF_FRIEND || !actor.lookForTargets(false)))
        return;

    // go into chase state

    if (actor.info->m_seesound) {
        int sound;
        sound = actor.info->m_seesound;

        if (!game->isRaven()) {
            switch (sound) {
            case sfx_posit1:
            case sfx_posit2:
            case sfx_posit3:
                sound = sfx_posit1 + game->m_rng.random(pr_see) % 3;
                break;

            case sfx_bgsit1:
            case sfx_bgsit2:
                sound = sfx_bgsit1 + game->m_rng.random(pr_see) % 2;
                break;

            default:
                break;
            }
        }

        if (actor.flags2 & (MF2_BOSS | MF2_FULLVOLSOUNDS)) {
            actor.m_game->startVoidSound(sound); // full volume
        } else {
            actor.startSound(sound);

            // [FG] make seesounds uninterruptible
            // if (full_sounds)
            //     S_UnlinkSound(actor);
        }
    }
    actor.setState((Statenum)actor.info->m_seestate);
}

void Mobj::explodeMissile() {
    if (m_game->isHeretic() && type == HERETIC_MT_WHIRLWIND) {
        if (++special2.i < 60) {
            return;
        }
    }

    momx = momy = momz = 0;

    setState((Statenum)m_game->m_mobjInfo[type].m_deathstate);

    if (!m_game->isRaven()) {
        tics -= m_game->m_rng.random(pr_explode) & 3;

        if (tics < 1) tics = 1;
    }

    flags &= ~MF_MISSILE;

    if (!m_game->isHexen()) {
        if (info->m_deathsound) startSound(info->m_deathsound);
    } else {
        switch (type) {
        case HEXEN_MT_SORCBALL1:
        case HEXEN_MT_SORCBALL2:
        case HEXEN_MT_SORCBALL3:
            m_game->startVoidSound(hexen_sfx_sorcerer_bigballexplode);
            break;
        case HEXEN_MT_SORCFX1:
            m_game->startVoidSound(hexen_sfx_sorcerer_headscream);
            break;
        default:
            if (info->m_deathsound) startSound(info->m_deathsound);
            break;
        }
    }
}

bool Mobj::checkMissileSpawn() {
    if (!m_game->isRaven()) {
        tics -= m_game->m_rng.random(pr_missile) & 3;
        if (tics < 1) tics = 1;
    }

    // move a little forward so an angle can
    // be computed if it immediately explodes

    if (m_game->isHeretic() && type == HERETIC_MT_BLASTERFX1) {
        // Ultra-fast ripper spawning missile
        x += (momx >> 3);
        y += (momy >> 3);
        z += (momz >> 3);
    } else {
        x += (momx >> 1);
        y += (momy >> 1);
        z += (momz >> 1);
    }

    // killough 8/12/98: for non-missile objects (e.g. grenades)
    if (!(flags & MF_MISSILE) && m_game->hasMBFFeatures()) return true;

    // killough 3/15/98: no dropoff (really = don't care for missiles)

    if (!m_game->m_map.tryMove(this, x, y, false)) {
        explodeMissile();
        return false;
    }

    return true;
}

bool Mobj::isSplashImmune(Mobj* spot) const {
    return // not default behaviour and same group
        m_game->m_mobjInfo[type].m_splash_group != SG_DEFAULT &&
        m_game->m_mobjInfo[type].m_splash_group == m_game->m_mobjInfo[spot->type].m_splash_group;
}

void Mobj::explode(Mobj& thingy) {
    Game* game = thingy.m_game;

    int damage = 128;
    int distance = 128;
    int flags = BF_DAMAGESOURCE;

    if (game->isRaven()) {
        switch (thingy.type) {
        case HERETIC_MT_FIREBOMB: // Time Bombs
        case HEXEN_MT_FIREBOMB: // Time Bombs
            thingy.z += 32 * FRACUNIT;
            thingy.flags &= ~MF_SHADOW;
            break;
        case HERETIC_MT_MNTRFX2: // Minotaur floor fire
            damage = 24;
            distance = damage;
            break;
        case HERETIC_MT_SOR2FX1: // D'Sparil missile
            damage = 80 + (game->m_rng.random(pr_heretic) & 31);
            distance = damage;
            break;
        case HEXEN_MT_MNTRFX2: // Minotaur floor fire
            damage = 24;
            break;
        case HEXEN_MT_BISHOP: // Bishop radius death
            damage = 25 + (game->m_rng.random(pr_hexen) & 15);
            break;
        case HEXEN_MT_HAMMER_MISSILE: // Fighter Hammer
            damage = 128;
            flags &= ~BF_DAMAGESOURCE;
            break;
        case HEXEN_MT_FSWORD_MISSILE: // Fighter Runesword
            damage = 64;
            flags &= ~BF_DAMAGESOURCE;
            break;
        case HEXEN_MT_CIRCLEFLAME: // Cleric Flame secondary flames
            damage = 20;
            flags &= ~BF_DAMAGESOURCE;
            break;
        case HEXEN_MT_SORCBALL1: // Sorcerer balls
        case HEXEN_MT_SORCBALL2:
        case HEXEN_MT_SORCBALL3:
            distance = 255;
            damage = 255;
            thingy.special_args[0] = 1; // don't play bounce
            break;
        case HEXEN_MT_SORCFX1: // Sorcerer spell 1
            damage = 30;
            break;
        case HEXEN_MT_SORCFX4: // Sorcerer spell 4
            damage = 20;
            break;
        case HEXEN_MT_TREEDESTRUCTIBLE:
            damage = 10;
            break;
        case HEXEN_MT_DRAGON_FX2:
            damage = 80;
            flags &= ~BF_DAMAGESOURCE;
            break;
        case HEXEN_MT_MSTAFF_FX:
            damage = 64;
            distance = 192;
            flags &= ~BF_DAMAGESOURCE;
            break;
        case HEXEN_MT_MSTAFF_FX2:
            damage = 80;
            distance = 192;
            flags &= ~BF_DAMAGESOURCE;
            break;
        case HEXEN_MT_POISONCLOUD:
            damage = 4;
            distance = 40;
            break;
        case HEXEN_MT_ZXMAS_TREE:
        case HEXEN_MT_ZSHRUB2:
            damage = 30;
            distance = 64;
            break;
        default:
            break;
        }
    }

    game->m_map.radiusAttack(&thingy, thingy.target.get(), damage, distance, flags);
    if (game->isHeretic() ||
        (game->isHexen() && thingy.z <= thingy.floorz + (distance << FRACBITS) && thingy.type != HEXEN_MT_POISONCLOUD))
        thingy.hitFloor();
}

int Mobj::faceMobj(Mobj* target, Angle* delta) {
    Angle diff;

    Angle angle1 = angle;
    Angle angle2 = m_game->pointToAngle2(x, y, target->x, target->y);
    if (angle2 > angle1) {
        diff = angle2 - angle1;
        if (diff > ANG180) {
            *delta = ANGLE_MAX - diff;
            return (0);
        } else {
            *delta = diff;
            return (1);
        }
    } else {
        diff = angle1 - angle2;
        if (diff > ANG180) {
            *delta = ANGLE_MAX - diff;
            return (1);
        } else {
            *delta = diff;
            return (0);
        }
    }
}

std::shared_ptr<Mobj> Mobj::spawnMissile(Mobj* dest, MobjType type) {
    Fixed z;
    Angle an;
    int dist;

    if (!m_game->isRaven()) {
        z = this->z + 32 * FRACUNIT;
    } else {
        switch (type) {
        case HERETIC_MT_MNTRFX1: // Minotaur swing attack missile
        case HEXEN_MT_MNTRFX1: // Minotaur swing attack missile
        case HEXEN_MT_ICEGUY_FX:
        case HEXEN_MT_HOLY_MISSILE:
            z = this->z + 40 * FRACUNIT;
            break;
        case HERETIC_MT_MNTRFX2: // Minotaur floor fire missile
            z = ONFLOORZ;
            break;
        case HEXEN_MT_MNTRFX2: // Minotaur floor fire missile
            z = ONFLOORZ + this->floorclip;
            break;
        case HERETIC_MT_SRCRFX1: // Sorcerer Demon fireball
            z = this->z + 48 * FRACUNIT;
            break;
        case HERETIC_MT_KNIGHTAXE: // Knight normal axe
        case HERETIC_MT_REDAXE: // Knight red power axe
            z = this->z + 36 * FRACUNIT;
            break;
        case HEXEN_MT_CENTAUR_FX:
            z = this->z + 45 * FRACUNIT;
            break;
        default:
            z = this->z + 32 * FRACUNIT;
            break;
        }

        if (m_game->isHexen())
            z -= this->floorclip;
        else if (this->flags2 & MF2_FEETARECLIPPED)
            z -= FOOTCLIPSIZE;
    }

    auto th = m_game->m_playManager.spawnMobj(this->x, this->y, z, type);

    if (th->info->m_seesound) th->startSound(th->info->m_seesound);

    th->target = Mobj::ref(this); // where it came from
    an = m_game->pointToAngle2(this->x, this->y, dest->x, dest->y);

    // fuzzy player
    if (dest->flags & MF_SHADOW) { // killough 5/5/98: remove dependence on order of evaluation:
        int t = m_game->m_rng.random(pr_shadow);
        an.m_value += (t - m_game->m_rng.random(pr_shadow)) << m_game->m_fuzzyAimShift;
    }

    th->angle = an;
    an.m_value >>= ANGLETOFINESHIFT;
    th->momx = Fixed::mul(th->info->m_speed, m_game->m_fineCosine[an]);
    th->momy = Fixed::mul(th->info->m_speed, m_game->m_fineSine[an]);

    dist = approxDistance(dest->x - this->x, dest->y - this->y);
    dist = dist / th->info->m_speed;

    if (dist < 1) dist = 1;

    th->momz = (dest->z - this->z) / dist;

    if (!m_game->isRaven()) {
        th->checkMissileSpawn();
        return th;
    }

    return (th->checkMissileSpawn() ? th : nullptr);
}

void Mobj::posAttack(Mobj& actor) {
    int angle, damage, slope, t;
    Game* game = actor.m_game;
    auto& map = actor.m_game->m_map;

    if (!actor.target) return;
    faceTarget(actor);
    angle = actor.angle;
    slope = map.aimLineAttack(&actor, angle, MISSILERANGE, 0); /* killough 8/2/98 */
    actor.startSound(sfx_pistol);

    // killough 5/5/98: remove dependence on order of evaluation:
    t = game->m_rng.random(pr_posattack);
    angle += (t - game->m_rng.random(pr_posattack)) << 20;
    damage = (game->m_rng.random(pr_posattack) % 5 + 1) * 3;
    map.lineAttack(&actor, angle, MISSILERANGE, slope, damage);
}

void Mobj::sPosAttack(Mobj& actor) {
    int i, bangle, slope;
    Game* game = actor.m_game;
    auto& map = actor.m_game->m_map;

    if (!actor.target) return;
    actor.startSound(sfx_shotgn);
    faceTarget(actor);
    bangle = actor.angle;
    slope = map.aimLineAttack(&actor, bangle, MISSILERANGE, 0); /* killough 8/2/98 */
    for (i = 0; i < 3; i++) { // killough 5/5/98: remove dependence on order of evaluation:
        int t = game->m_rng.random(pr_sposattack);
        int angle = bangle + ((t - game->m_rng.random(pr_sposattack)) << 20);
        int damage = ((game->m_rng.random(pr_sposattack) % 5) + 1) * 3;
        map.lineAttack(&actor, angle, MISSILERANGE, slope, damage);
    }
}

void Mobj::cPosAttack(Mobj& actor) {
    int angle, bangle, damage, slope, t;
    Game* game = actor.m_game;
    auto& map = actor.m_game->m_map;

    if (!actor.target) return;
    actor.startSound(sfx_shotgn);
    faceTarget(actor);
    bangle = actor.angle;
    slope = map.aimLineAttack(&actor, bangle, MISSILERANGE, 0); /* killough 8/2/98 */

    // killough 5/5/98: remove dependence on order of evaluation:
    t = game->m_rng.random(pr_cposattack);
    angle = bangle + ((t - game->m_rng.random(pr_cposattack)) << 20);
    damage = ((game->m_rng.random(pr_cposattack) % 5) + 1) * 3;
    map.lineAttack(&actor, angle, MISSILERANGE, slope, damage);
}

void Mobj::cPosRefire(Mobj& actor) {
    Game* game = actor.m_game;
    auto& map = actor.m_game->m_map;

    // keep firing unless target got out of sight
    faceTarget(actor);

    /* killough 12/98: Stop firing if a friend has gotten in the way */
    if (actor.hitFriend()) goto stop;

    /* killough 11/98: prevent refiring on friends continuously */
    if (game->m_rng.random(pr_cposrefire) < 40) {
        if (actor.target && actor.flags & actor.target->flags & MF_FRIEND)
            goto stop;
        else
            return;
    }

    if (!actor.target || actor.target->health <= 0 || !map.checkSight(&actor, actor.target.get()))
    stop:
        actor.setState((Statenum)actor.info->m_seestate);
}

void Mobj::spidRefire(Mobj& actor) {
    Game* game = actor.m_game;
    auto& map = actor.m_game->m_map;

    // keep firing unless target got out of sight
    faceTarget(actor);

    /* killough 12/98: Stop firing if a friend has gotten in the way */
    if (actor.hitFriend()) goto stop;

    if (game->m_rng.random(pr_spidrefire) < 10) return;

    // killough 11/98: prevent refiring on friends continuously
    if (!actor.target || actor.target->health <= 0 || actor.flags & actor.target->flags & MF_FRIEND ||
        !map.checkSight(&actor, actor.target.get()))
    stop:
        actor.setState((Statenum)actor.info->m_seestate);
}

void Mobj::bspiAttack(Mobj& actor) {
    if (!actor.target) return;
    Game* game = actor.m_game;
    auto& map = actor.m_game->m_map;

    faceTarget(actor);
    actor.spawnMissile(actor.target.get(), MT_ARACHPLAZ); // launch a missile
}

void Mobj::troopAttack(Mobj& actor) {
    if (!actor.target) return;
    Game* game = actor.m_game;
    auto& map = actor.m_game->m_map;

    faceTarget(actor);
    if (actor.checkMeleeRange()) {
        int damage;
        actor.startSound(sfx_claw);
        damage = (game->m_rng.random(pr_troopattack) % 8 + 1) * 3;
        actor.target->dealDamage(&actor, &actor, damage);
        return;
    }
    actor.spawnMissile(actor.target.get(), MT_TROOPSHOT); // launch a missile
}

void Mobj::sargAttack(Mobj& actor) {
    if (!actor.target) return;
    Game* game = actor.m_game;
    auto& map = actor.m_game->m_map;

    faceTarget(actor);
    if (game->m_compLevel == doom_12_compatibility) {
        int damage = ((game->m_rng.random(pr_sargattack) % 10) + 1) * 4;
        map.lineAttack(&actor, actor.angle, MELEERANGE, 0, damage);
    } else {
        if (actor.checkMeleeRange()) {
            int damage = ((game->m_rng.random(pr_sargattack) % 10) + 1) * 4;
            actor.target->dealDamage(&actor, &actor, damage);
        }
    }
}

void Mobj::bfgSpray(Mobj& mo) {
    int i;
    Game* game = mo.m_game;
    auto& map = game->m_map;

    for (i = 0; i < 40; i++) // offset angles from its attack angle
    {
        int j, damage;
        Angle an = mo.angle - ANG90 / 2 + ANG90 / 40 * i;

        // mo.target is the originator (player) of the missile

        // killough 8/2/98: make autoaiming prefer enemies
        if (!game->hasMBFFeatures() ||
            (map.aimLineAttack(mo.target.get(), an, 16 * 64 * FRACUNIT, MF_FRIEND), !map.m_lineTarget))
            map.aimLineAttack(mo.target.get(), an, 16 * 64 * FRACUNIT, 0);

        if (!map.m_lineTarget) continue;

        game->m_playManager.spawnMobj(map.m_lineTarget->x,
                                      map.m_lineTarget->y,
                                      map.m_lineTarget->z + (map.m_lineTarget->height >> 2),
                                      MT_EXTRABFG);

        for (damage = j = 0; j < 15; j++) damage += (game->m_rng.random(pr_bfg) & 7) + 1;

        map.m_lineTarget->dealDamage(mo.target.get(), mo.target.get(), damage);
    }
}

bool Mobj::healCorpse(int radius, Statenum healstate, SfxEnum healsound) {
    int xl, xh;
    int yl, yh;
    int bx, by;

    auto& map = m_game->m_map;

    if (this->movedir != DI_NODIR) {
        // check for corpses to raise
        map.m_vileTryX = this->x + this->info->m_speed * xspeed[this->movedir];
        map.m_vileTryY = this->y + this->info->m_speed * yspeed[this->movedir];

        xl = map.getSafeBlockX(map.m_vileTryX - map.m_blockmap.m_xOrigin - MAXRADIUS * 2);
        xh = map.getSafeBlockX(map.m_vileTryX - map.m_blockmap.m_xOrigin + MAXRADIUS * 2);
        yl = map.getSafeBlockY(map.m_vileTryY - map.m_blockmap.m_yOrigin - MAXRADIUS * 2);
        yh = map.getSafeBlockY(map.m_vileTryY - map.m_blockmap.m_yOrigin + MAXRADIUS * 2);

        map.m_vileObj = this;
        map.m_vileTryRadius = radius;
        for (bx = xl; bx <= xh; bx++) {
            for (by = yl; by <= yh; by++) {
                // Call PIT_VileCheck to check
                // whether object is a corpse
                // that canbe raised.
                if (!map.blockThingsIterator(bx, by, [&](Mobj* mo) { return map.ITVileCheck(mo); })) {
                    // got one!
                    Mobj* temp = this->target.get();
                    Mobj* corpsehit = map.m_corpseHit;
                    this->target = Mobj::ref(corpsehit);
                    faceTarget(*this);
                    this->target = Mobj::ref(temp);

                    setState(healstate);
                    corpsehit->startSound(healsound);
                    MobjInfo* info = corpsehit->info;

                    corpsehit->setState((Statenum)info->m_raisestate);

                    if (m_game->m_comp[comp_vile]) // phares
                        corpsehit->height.m_value <<= 2; //   |
                    else //   V
                    {
                        corpsehit->height = info->m_height; // fix Ghost bug
                        corpsehit->radius = info->m_radius; // fix Ghost bug
                    } // phares

                    /* killough 7/18/98:
          * friendliness is transferred from AV to raised corpse
          */
                    corpsehit->flags = (info->m_flags & ~MF_FRIEND) | (this->flags & MF_FRIEND);
                    corpsehit->flags = corpsehit->flags | MF_RESSURECTED; //e6y

                    // dsda_WatchResurrection(corpsehit, actor);

                    // Allow ghost monsters to be rendered translucent
                    // if (corpsehit->height == 0 && corpsehit->radius == 0 &&
                    //     dsda_IntConfig(dsda_config_translucent_ghosts))
                    //     corpsehit->flags |= MF_TRANSLUCENT;

                    if (!((corpsehit->flags ^ MF_COUNTKILL) & (MF_FRIEND | MF_COUNTKILL))) m_game->m_totalLive++;

                    corpsehit->health = corpsehit->getSpawnHealth();
                    corpsehit->color = 0;
                    corpsehit->target = nullptr;

                    if (m_game->hasMBFFeatures()) { /* kilough 9/9/98 */
                        corpsehit->lastenemy = nullptr;
                        corpsehit->flags &= ~MF_JUSTHIT;
                    }

                    /* killough 8/29/98: add to appropriate thread */
                    m_game->m_playManager.updateThinkerClass(corpsehit->shared_from_this());

                    return true;
                }
            }
        }
    }
    return false;
}

void Mobj::vileChase(Mobj& actor) {
    if (!actor.healCorpse(actor.m_game->m_mobjInfo[MT_VILE].m_radius, S_VILE_HEAL1, sfx_slop))
        chase(actor); // Return to normal attack.
}

void Mobj::fire(Mobj& actor) {
    unsigned an;
    auto dest = actor.tracer;

    if (!dest) return;

    Game* game = actor.m_game;

    auto target = Mobj::substNullMobj(actor.target, game);

    // don't move it if the vile lost sight
    if (!game->m_map.checkSight(target.get(), dest.get())) return;

    an = dest->angle >> ANGLETOFINESHIFT;

    actor.unlinkFromPosition();
    actor.x = dest->x + Fixed::mul(24 * FRACUNIT, game->m_fineCosine[an]);
    actor.y = dest->y + Fixed::mul(24 * FRACUNIT, game->m_fineSine[an]);
    actor.z = dest->z;
    actor.linkFromPosition();
}

void Mobj::vileTarget(Mobj& actor) {
    if (!actor.target) return;

    faceTarget(actor);

    // killough 12/98: fix Vile fog coordinates // CPhipps - compatibility optioned
    auto fog = actor.m_game->m_playManager.spawnMobj(
        actor.target->x,
        (actor.m_game->m_compLevel < lxdoom_1_compatibility) ? actor.target->x : actor.target->y,
        actor.target->z,
        MT_FIRE);

    actor.tracer = fog;
    fog->target = Mobj::ref(&actor);
    fog->tracer = actor.target;
    fire(*fog);
}

void Mobj::startFire(Mobj& actor) {
    actor.startSound(sfx_flamst);
    fire(actor);
}

void Mobj::fireCrackle(Mobj& actor) {
    actor.startSound(sfx_flame);
    fire(actor);
}

void Mobj::doTracer(Mobj& actor) {
    Game* game = actor.m_game;

    /* killough 1/18/98: this is why some missiles do not have smoke
   * and some do. Also, internal demos start at random gametics, thus
   * the bug in which revenants cause internal demos to go out of sync.
   *
   * killough 3/6/98: fix revenant internal demo bug by subtracting
   * levelstarttic from gametic.
   *
   * killough 9/29/98: use new "basetic" so that demos stay in sync
   * during pauses and menu activations, while retaining old demo sync.
   *
   * leveltime would have been better to use to start with in Doom, but
   * since old demos were recorded using gametic, we must stick with it,
   * and improvise around it (using leveltime causes desync across levels).
   */

    if (game->boomLogicTic() & 3) return;

    // spawn a puff of smoke behind the rocket
    game->m_playManager.spawnPuff(actor.x, actor.y, actor.z);

    auto th = game->m_playManager.spawnMobj(actor.x - actor.momx, actor.y - actor.momy, actor.z, MT_SMOKE);

    th->momz = FRACUNIT;
    th->tics -= game->m_rng.random(pr_tracer) & 3;
    if (th->tics < 1) th->tics = 1;

    // adjust direction
    auto dest = actor.tracer;

    if (!dest || dest->health <= 0) return;

    // change angle
    Angle exact = game->pointToAngle2(actor.x, actor.y, dest->x, dest->y);
    constexpr int TRACEANGLE = 0xc000000;

    if (exact != actor.angle) {
        if (exact - actor.angle > 0x80000000) {
            actor.angle.m_value -= TRACEANGLE;
            if (exact - actor.angle < 0x80000000) actor.angle = exact;
        } else {
            actor.angle.m_value += TRACEANGLE;
            if (exact - actor.angle > 0x80000000) actor.angle = exact;
        }
    }

    exact = actor.angle >> ANGLETOFINESHIFT;
    actor.momx = Fixed::mul(actor.info->m_speed, game->m_fineCosine[exact]);
    actor.momy = Fixed::mul(actor.info->m_speed, game->m_fineSine[exact]);

    // change slope
    Fixed dist = approxDistance(dest->x - actor.x, dest->y - actor.y);

    dist = dist / actor.info->m_speed;

    if (dist < 1) dist = 1;

    Fixed slope = (dest->z + 40 * FRACUNIT - actor.z) / dist;

    if (slope < actor.momz)
        actor.momz -= FRACUNIT / 8;
    else
        actor.momz += FRACUNIT / 8;
}

void Mobj::headAttack(Mobj& actor) {
    static int atkResolve1[] = {50, 150};
    static int atkResolve2[] = {150, 200};

    Game* game = actor.m_game;
    auto& map = actor.m_game->m_map;

    // Ice ball     (close 20% : far 60%)
    // Fire column  (close 40% : far 20%)
    // Whirlwind    (close 40% : far 20%)
    // Distance threshold = 8 cells

    auto target = actor.target;
    if (!target) return;

    faceTarget(actor);

    if (actor.checkMeleeRange()) {
        int damage = game->isHeretic() ? game->m_rng.hitDice(6) : (game->m_rng.random(pr_headattack) % 6 + 1) * 10;
        target->dealDamage(&actor, &actor, damage);
        return;
    }

    if (!game->isHeretic()) {
        actor.spawnMissile(target.get(), MT_HEADSHOT);
        return;
    }

    int dist = approxDistance(actor.x - target->x, actor.y - target->y) > 8 * 64 * FRACUNIT;
    int randAttack = game->m_rng.random(pr_heretic);
    if (randAttack < atkResolve1[dist]) { // Ice ball
        actor.spawnMissile(target.get(), HERETIC_MT_HEADFX1);
        actor.startSound(heretic_sfx_hedat2);
    } else if (randAttack < atkResolve2[dist]) { // Fire column
        auto baseFire = actor.spawnMissile(target.get(), HERETIC_MT_HEADFX3);
        if (baseFire != nullptr) {
            baseFire->setState(HERETIC_S_HEADFX3_4); // Don't grow
            for (size_t i = 0; i < 5; i++) {
                auto fire = game->m_playManager.spawnMobj(baseFire->x, baseFire->y, baseFire->z, HERETIC_MT_HEADFX3);
                if (i == 0) {
                    actor.startSound(heretic_sfx_hedat1);
                }
                fire->target = baseFire->target;
                fire->angle = baseFire->angle;
                fire->momx = baseFire->momx;
                fire->momy = baseFire->momy;
                fire->momz = baseFire->momz;
                fire->damage = 0;
                fire->health = (i + 1) * 2;
                fire->checkMissileSpawn();
            }
        }
    } else { // Whirlwind
        auto mo = actor.spawnMissile(target.get(), HERETIC_MT_WHIRLWIND);
        if (mo != nullptr) {
            mo->z -= 32 * FRACUNIT;
            mo->special1.m = target;
            mo->special2.i = 50; // Timer for active sound
            mo->health = 20 * TICRATE; // Duration
            actor.startSound(heretic_sfx_hedat3);
        }
    }
}

void Mobj::cyberAttack(Mobj& actor) {
    Game* game = actor.m_game;
    auto& map = actor.m_game->m_map;
    if (!actor.target) return;
    faceTarget(actor);
    actor.spawnMissile(actor.target.get(), MT_ROCKET);
}

void Mobj::bruisAttack(Mobj& actor) {
    if (!actor.target) return;
    Game* game = actor.m_game;
    auto& map = actor.m_game->m_map;

    if (actor.checkMeleeRange()) {
        int damage;
        actor.startSound(sfx_claw);
        damage = (game->m_rng.random(pr_bruisattack) % 8 + 1) * 10;
        actor.target->dealDamage(&actor, &actor, damage);
        return;
    }
    actor.spawnMissile(actor.target.get(), MT_BRUISERSHOT); // launch a missile
}

void Mobj::skelMissile(Mobj& actor) {
    if (!actor.target) return;
    Game* game = actor.m_game;
    auto& map = actor.m_game->m_map;

    faceTarget(actor);
    actor.z += 16 * FRACUNIT; // so missile spawns higher
    auto mo = actor.spawnMissile(actor.target.get(), MT_TRACER);
    actor.z -= 16 * FRACUNIT; // back to normal

    mo->x += mo->momx;
    mo->y += mo->momy;
    mo->tracer = actor.target;
}

void Mobj::skelWhoosh(Mobj& actor) {
    if (!actor.target) return;
    faceTarget(actor);
    actor.startSound(sfx_skeswg);
}

void Mobj::skelFist(Mobj& actor) {
    if (!actor.target) return;
    Game* game = actor.m_game;
    auto& map = actor.m_game->m_map;

    faceTarget(actor);
    if (actor.checkMeleeRange()) {
        int damage = ((game->m_rng.random(pr_skelfist) % 10) + 1) * 6;
        actor.startSound(sfx_skepch);
        actor.target->dealDamage(&actor, &actor, damage);
    }
}

void Mobj::vileAttack(Mobj& actor) {
    if (!actor.target) return;
    Game* game = actor.m_game;
    auto& map = actor.m_game->m_map;

    faceTarget(actor);

    if (!map.checkSight(&actor, actor.target.get())) return;

    actor.startSound(sfx_barexp);
    actor.target->dealDamage(&actor, &actor, 20);
    actor.target->momz = 1000 * FRACUNIT / actor.target->info->m_mass;

    int an = actor.angle >> ANGLETOFINESHIFT;

    auto fire = actor.tracer;

    if (!fire) return;

    // move the fire between the vile and the player
    fire->x = actor.target->x - Fixed::mul(24 * FRACUNIT, game->m_fineCosine[an]);
    fire->y = actor.target->y - Fixed::mul(24 * FRACUNIT, game->m_fineSine[an]);
    map.radiusAttack(fire.get(), &actor, 70, 70, BF_DAMAGESOURCE | BF_HORIZONTAL);
}

constexpr int FATSPREAD = ANG90 / 8;

void Mobj::fatRaise(Mobj& actor) {
    faceTarget(actor);
    actor.startSound(sfx_manatk);
}

void Mobj::fatAttack1(Mobj& actor) {
    if (!actor.target) return;

    Game* game = actor.m_game;

    faceTarget(actor);

    // Change direction  to ...
    actor.angle.m_value += FATSPREAD;
    auto target = Mobj::substNullMobj(actor.target, game);
    actor.spawnMissile(target.get(), MT_FATSHOT);

    auto mo = actor.spawnMissile(target.get(), MT_FATSHOT);
    mo->angle.m_value += FATSPREAD;
    int an = mo->angle >> ANGLETOFINESHIFT;
    mo->momx = Fixed::mul(mo->info->m_speed, game->m_fineCosine[an]);
    mo->momy = Fixed::mul(mo->info->m_speed, game->m_fineSine[an]);
}

void Mobj::fatAttack2(Mobj& actor) {
    if (!actor.target) return;

    Game* game = actor.m_game;

    faceTarget(actor);

    // Now here choose opposite deviation.
    actor.angle.m_value -= FATSPREAD;
    auto target = Mobj::substNullMobj(actor.target, game);
    actor.spawnMissile(target.get(), MT_FATSHOT);

    auto mo = actor.spawnMissile(target.get(), MT_FATSHOT);
    mo->angle.m_value -= FATSPREAD * 2;
    int an = mo->angle >> ANGLETOFINESHIFT;
    mo->momx = Fixed::mul(mo->info->m_speed, game->m_fineCosine[an]);
    mo->momy = Fixed::mul(mo->info->m_speed, game->m_fineSine[an]);
}

void Mobj::fatAttack3(Mobj& actor) {
    if (!actor.target) return;

    Game* game = actor.m_game;

    faceTarget(actor);
    auto target = Mobj::substNullMobj(actor.target, game);

    auto mo = actor.spawnMissile(target.get(), MT_FATSHOT);
    mo->angle.m_value -= FATSPREAD / 2;
    int an = mo->angle >> ANGLETOFINESHIFT;
    mo->momx = Fixed::mul(mo->info->m_speed, game->m_fineCosine[an]);
    mo->momy = Fixed::mul(mo->info->m_speed, game->m_fineSine[an]);

    mo = actor.spawnMissile(target.get(), MT_FATSHOT);
    mo->angle.m_value += FATSPREAD / 2;
    an = mo->angle >> ANGLETOFINESHIFT;
    mo->momx = Fixed::mul(mo->info->m_speed, game->m_fineCosine[an]);
    mo->momy = Fixed::mul(mo->info->m_speed, game->m_fineSine[an]);
}

constexpr int SKULLSPEED = 20 * FRACUNIT;

void Mobj::skullAttack(Mobj& actor) {
    if (!actor.target) return;
    Game* game = actor.m_game;

    auto dest = actor.target;
    actor.flags |= MF_SKULLFLY;

    actor.startSound(actor.info->m_attacksound);
    faceTarget(actor);
    Angle an = actor.angle >> ANGLETOFINESHIFT;
    actor.momx = Fixed::mul(SKULLSPEED, game->m_fineCosine[an]);
    actor.momy = Fixed::mul(SKULLSPEED, game->m_fineSine[an]);
    int dist = approxDistance(dest->x - actor.x, dest->y - actor.y);
    dist = dist / SKULLSPEED;

    if (dist < 1) dist = 1;
    actor.momz = (dest->z + (dest->height >> 1) - actor.z) / dist;
}

void Mobj::betaSkullAttack(Mobj& actor) {
    Game* game = actor.m_game;

    if (game->m_compLevel < mbf_compatibility) return;

    if (!actor.target || actor.target->type == MT_SKULL) return;

    actor.startSound(actor.info->m_attacksound);
    faceTarget(actor);
    int damage = (game->m_rng.random(pr_skullfly) % 8 + 1) * actor.info->m_damage;
    actor.target->dealDamage(&actor, &actor, damage);
}

void Mobj::stop(Mobj& actor) {
    if (actor.m_game->m_compLevel < mbf_compatibility) return;

    actor.momx = actor.momy = actor.momz = 0;
}

void Mobj::painShootSkull(Angle angle) {
    Fixed x, y, z;

    auto& map = this->m_game->m_map;

    // The original code checked for 20 skulls on the level,            // phares
    // and wouldn't spit another one if there were. If not in           // phares
    // compatibility mode, we remove the limit.                         // phares
    // phares
    if (m_game->m_comp[comp_pain]) /* killough 10/98: compatibility-optioned */
    {
        // count total number of skulls currently on the level
        int count = 0;
        for (auto& thinker : m_game->m_playManager.m_thinkers[th_all]) {
            if (auto mobj = dyn_cast<Mobj>(thinker)) {
                if (mobj->type == MT_SKULL) {
                    count++;
                }
            }
        }
        if (count > 20) // phares
            return; // phares
    }

    // okay, there's room for another one

    Angle an = angle >> ANGLETOFINESHIFT;

    int prestep = 4 * FRACUNIT + 3 * (this->info->m_radius + m_game->m_mobjInfo[MT_SKULL].m_radius) / 2;

    x = this->x + Fixed::mul(prestep, m_game->m_fineCosine[an]);
    y = this->y + Fixed::mul(prestep, m_game->m_fineSine[an]);
    z = this->z + 8 * FRACUNIT;

    std::shared_ptr<Mobj> newmobj;

    if (m_game->m_comp[comp_skull]) /* killough 9/98: compatibility-optioned */
        newmobj = m_game->m_playManager.spawnMobj(x, y, z, MT_SKULL); // phares
    else //   V
    {
        // Check whether the Lost Soul is being fired through a 1-sided
        // wall or an impassible line, or a "monsters can't cross" line.
        // If it is, then we don't allow the spawn. This is a bug fix, but
        // it should be considered an enhancement, since it may disturb
        // existing demos, so don't do it in compatibility mode.

        if (map.checkSides(this, x, y)) return;

        newmobj = m_game->m_playManager.spawnMobj(x, y, z, MT_SKULL);

        // Check to see if the new Lost Soul's z value is above the
        // ceiling of its new sector, or below the floor. If so, kill it.

        if ((newmobj->z > (newmobj->subsector->sector->ceilingheight - newmobj->height)) ||
            (newmobj->z < newmobj->subsector->sector->floorheight)) {
            // kill it immediately
            newmobj->dealDamage(this, this, 10000);
            return; //   ^
        } //   |
    } // phares

    /* killough 7/20/98: PEs shoot lost souls with the same friendliness */
    newmobj->flags = (newmobj->flags & ~MF_FRIEND) | (this->flags & MF_FRIEND);

    /* killough 8/29/98: add to appropriate thread */
    m_game->m_playManager.updateThinkerClass(newmobj);

    // Check for movements.
    // killough 3/15/98: don't jump over dropoffs:

    if (!map.tryMove(newmobj.get(), newmobj->x, newmobj->y, false)) {
        // kill it immediately
        newmobj->dealDamage(this, this, 10000);
        return;
    }

    newmobj->target = this->target;
    skullAttack(*newmobj.get());
}

void Mobj::painAttack(Mobj& actor) {
    if (!actor.target) return;
    faceTarget(actor);
    actor.painShootSkull(actor.angle);
}

void Mobj::painDie(Mobj& actor) {
    fall(actor);
    actor.painShootSkull(actor.angle + ANG90);
    actor.painShootSkull(actor.angle + ANG180);
    actor.painShootSkull(actor.angle + ANG270);
}

void Mobj::hoof(Mobj& mo) {
    mo.startSound(sfx_hoof);
    chase(mo);
}

void Mobj::metal(Mobj& mo) {
    mo.startSound(sfx_metal);
    chase(mo);
}

void Mobj::babyMetal(Mobj& mo) {
    mo.startSound(sfx_bspwlk);
    chase(mo);
}

void Mobj::startSound(int sfxId) {
    if (subsector && subsector->sector->flags & SECF_SILENT) {
        return;
    }
    m_game->startSound(this, sfxId);
}

void Mobj::playerScream(Mobj& actor) {
    int sound = sfx_pldeth; // Default death sound.
    if (WadManager::get()->getGameMode() != shareware && actor.health < -50)
        sound = sfx_pdiehi; // IF THE PLAYER DIES LESS THAN -50% WITHOUT GIBBING
    actor.startSound(sound);
}

void Mobj::vileStart(Mobj& mo) {
    mo.startSound(sfx_vilatk);
}

void Mobj::keenDie(Mobj& mo) {
    fall(mo);

    auto& list = mo.m_game->m_playManager.m_thinkers[th_all];

    for (auto& thinker : list) {
        if (auto mo2 = dyn_cast<Mobj>(thinker.get())) {
            if (mo2 != &mo && mo2->type == mo.type && mo2->health > 0) {
                return;
            }
        }
    }

    Linedef junk;
    junk.special_args[0] = 666;
    mo.m_game->m_playManager.doDoor(&junk, openDoor);
}

void Mobj::die(Mobj& mo) {
    if (mo.m_game->m_compLevel < lxdoom_1_compatibility &&
        !mo.m_game->m_prboomComp[PC_APPLY_MBF_CODEPOINTERS_TO_ANY_COMPLEVEL].state)
        return;

    mo.dealDamage(nullptr, nullptr, mo.health);
}

void Mobj::detonate(Mobj& mo) {
    if (mo.m_game->m_compLevel < lxdoom_1_compatibility &&
        !mo.m_game->m_prboomComp[PC_APPLY_MBF_CODEPOINTERS_TO_ANY_COMPLEVEL].state)
        return;

    mo.m_game->m_map.radiusAttack(&mo, mo.target.get(), mo.info->m_damage, mo.info->m_damage, BF_DAMAGESOURCE);
}

void Mobj::mushroom(Mobj& actor) {
    int i, j, n;

    Game* game = actor.m_game;
    auto& map = game->m_map;

    // Mushroom parameters are part of code pointer's state
    bool use_misc;
    Fixed misc1, misc2;

    if (game->m_compLevel < lxdoom_1_compatibility &&
        !game->m_prboomComp[PC_APPLY_MBF_CODEPOINTERS_TO_ANY_COMPLEVEL].state)
        return;

    use_misc = game->isMBF21() ||
        (game->m_compLevel == mbf_compatibility &&
         !game->m_prboomComp[PC_DO_NOT_USE_MISC12_FRAME_PARAMETERS_IN_A_MUSHROOM].state);
    misc1 = ((use_misc && actor.state->m_misc1) ? actor.state->m_misc1 : FRACUNIT * 4);
    misc2 = ((use_misc && actor.state->m_misc2) ? actor.state->m_misc2 : FRACUNIT / 2);
    n = actor.info->m_damage;

    explode(actor); // First make normal explosion

    // Now launch mushroom cloud
    for (i = -n; i <= n; i += 8)
        for (j = -n; j <= n; j += 8) {
            Mobj target = actor;
            target.x += i << FRACBITS; // Aim in many directions from source
            target.y += j << FRACBITS;
            target.z += approxDistance(i, j) * misc1; // Aim up fairly high
            auto mo = actor.spawnMissile(&target, MT_FATSHOT); // Launch fireball
            mo->momx = Fixed::mul(mo->momx, misc2);
            mo->momy = Fixed::mul(mo->momy, misc2); // Slow down a bit
            mo->momz = Fixed::mul(mo->momz, misc2);
            mo->flags &= ~MF_NOGRAVITY; // Make debris fall under gravity
        }
}

bool Mobj::checkBossDeath() {
    // make sure there is a player alive for victory
    size_t i = 0;
    for (; i < m_game->m_maxPlayers; i++)
        if (m_game->m_playerInfo[i].m_inGame && m_game->m_players[i].playerHealth > 0) break;

    if (i == m_game->m_maxPlayers) return false; // no one left alive, so do not end game

    // scan the remaining thinkers to see
    // if all bosses are dead
    for (auto& thinker : m_game->m_playManager.m_thinkers[th_all])
        if (auto mo2 = dyn_cast<Mobj>(thinker.get())) {
            if (mo2 != this && mo2->type == this->type && mo2->health > 0) return false; // other boss not dead
        }

    return true;
}

void Mobj::bossDeath(Mobj& mo) {
    Linedef junk;

    Game* game = mo.m_game;

    // heretic_note: probably we can adopt the clean heretic style and merge
    // if (game->isHeretic())
    //     return Heretic_A_BossDeath(mo);

    // if (dsda_BossAction(mo)) { TODO
    //     return;
    // }

    if (WadManager::get()->getGameMode() == commercial) {
        if (game->m_map.m_mapNum != 7) return;

        if (!(mo.flags2 & (MF2_MAP07BOSS1 | MF2_MAP07BOSS2))) return;
    } else {
        // e6y
        // Additional check of gameepisode is necessary, because
        // there is no right or wrong solution for E4M6 in original EXEs,
        // there's nothing to emulate.
        if (game->m_comp[comp_666] && game->m_map.m_episode < 4) {
            // e6y
            // Only following checks are present in doom2.exe ver. 1.666 and 1.9
            // instead of separate checks for each episode in doomult.exe, plutonia.exe and tnt.exe
            // There is no more desync on doom.wad\episode3.lmp
            // http://www.doomworld.com/idgames/index.php?id=6909
            if (game->m_map.m_mapNum != 8) return;
            if (mo.flags2 & MF2_E1M8BOSS && game->m_map.m_episode != 1) return;
        } else {
            switch (game->m_map.m_episode) {
            case 1:
                if (game->m_map.m_mapNum != 8) return;

                if (!(mo.flags2 & MF2_E1M8BOSS)) return;
                break;

            case 2:
                if (game->m_map.m_mapNum != 8) return;

                if (!(mo.flags2 & MF2_E2M8BOSS)) return;
                break;

            case 3:
                if (game->m_map.m_mapNum != 8) return;

                if (!(mo.flags2 & MF2_E3M8BOSS)) return;

                break;

            case 4:
                switch (game->m_map.m_mapNum) {
                case 6:
                    if (!(mo.flags2 & MF2_E4M6BOSS)) return;
                    break;

                case 8:
                    if (!(mo.flags2 & MF2_E4M8BOSS)) return;
                    break;

                default:
                    return;
                    break;
                }
                break;

            default:
                if (game->m_map.m_mapNum != 8) return;
                break;
            }
        }
    }

    if (!mo.checkBossDeath()) {
        return;
    }

    // victory!
    if (WadManager::get()->getGameMode() == commercial) {
        if (game->m_map.m_mapNum == 7) {
            if (mo.flags2 & MF2_MAP07BOSS1) {
                junk.special_args[0] = 666;
                game->m_playManager.doFloor(&junk, lowerFloorToLowest);
                return;
            }

            if (mo.flags2 & MF2_MAP07BOSS2) {
                junk.special_args[0] = 667;
                game->m_playManager.doFloor(&junk, raiseToTexture);
                return;
            }
        }
    } else {
        switch (game->m_map.m_episode) {
        case 1:
            junk.special_args[0] = 666;
            game->m_playManager.doFloor(&junk, lowerFloorToLowest);
            return;
            break;

        case 4:
            switch (game->m_map.m_mapNum) {
            case 6:
                junk.special_args[0] = 666;
                game->m_playManager.doDoor(&junk, blazeOpen);
                return;
                break;

            case 8:
                junk.special_args[0] = 666;
                game->m_playManager.doFloor(&junk, lowerFloorToLowest);
                return;
                break;
            }
        }
    }
    mo.m_game->exitLevel(0);
}

void Mobj::brainAwake(Mobj& actor) {
    Game* game = actor.m_game;
    //e6y
    if (game->hasDemoCompatibility() && !game->m_prboomComp[PC_BOOM_BRAINAWAKE].state) {
        game->m_brain.targeton = 0;
        game->m_brain.easy = 0;
    }

    game->startVoidSound(sfx_bossit); // killough 3/26/98: only generates sound now
}

void Mobj::brainPain(Mobj& actor) {
    actor.m_game->startVoidSound(sfx_bospn);
}

void Mobj::brainScream(Mobj& mo) {
    Game* game = mo.m_game;
    for (int x = mo.x - 196 * FRACUNIT; x < mo.x + 320 * FRACUNIT; x += FRACUNIT * 8) {
        int y = mo.y - 320 * FRACUNIT;
        int z = 128 + game->m_rng.random(pr_brainscream) * 2 * FRACUNIT;
        auto th = game->m_playManager.spawnMobj(x, y, z, MT_ROCKET);
        th->momz = game->m_rng.random(pr_brainscream) * 512;
        th->setState(S_BRAINEXPLODE1);
        th->tics -= game->m_rng.random(pr_brainscream) & 7;
        if (th->tics < 1) th->tics = 1;
    }
    game->startVoidSound(sfx_bosdth);
}

void Mobj::brainExplode(Mobj& mo) {
    Game* game = mo.m_game;
    int t = game->m_rng.random(pr_brainexp);
    int x = mo.x + (t - game->m_rng.random(pr_brainexp)) * 2048;
    int y = mo.y;
    int z = 128 + game->m_rng.random(pr_brainexp) * 2 * FRACUNIT;
    auto th = game->m_playManager.spawnMobj(x, y, z, MT_ROCKET);
    th->momz = game->m_rng.random(pr_brainexp) * 512;
    th->setState(S_BRAINEXPLODE1);
    th->tics -= game->m_rng.random(pr_brainexp) & 7;
    if (th->tics < 1) th->tics = 1;
}

void Mobj::brainDie(Mobj& mo) {
    mo.m_game->exitLevel(0);
}

void Mobj::brainSpit(Mobj& mo) {
    Game* game = mo.m_game;
    auto& targets = game->m_brainTargets;
    auto& brain = game->m_brain;
    if (targets.empty()) // killough 4/1/98: ignore if no targets
        return;

    brain.easy ^= 1; // killough 3/26/98: use brain struct
    if (game->m_skillInfo->flags & SI_EASY_BOSS_BRAIN && !brain.easy) return;

    // shoot a cube at current target
    Mobj* targ = targets[brain.targeton++]; // killough 3/26/98:
    brain.targeton %= targets.size(); // Use brain struct for targets

    // spawn brain missile
    auto newmobj = mo.spawnMissile(targ, MT_SPAWNSHOT);

    // e6y: do not crash with 'incorrect' DEHs
    if (!newmobj || !newmobj->state || newmobj->momy == 0 || newmobj->state->m_tics == 0)
        utils::abort("Mobj::brainSpit: can't spawn brain missile (incorrect DEH)");

    newmobj->target = Mobj::ref(targ);
    newmobj->reactiontime = (short)(((targ->y - mo.y) / newmobj->momy) / newmobj->state->m_tics);

    // killough 7/18/98: brain friendliness is transferred
    newmobj->flags = (newmobj->flags & ~MF_FRIEND) | (mo.flags & MF_FRIEND);

    // killough 8/29/98: add to appropriate thread
    game->m_playManager.updateThinkerClass(newmobj);

    game->startVoidSound(sfx_bospit);
}

void Mobj::spawnSound(Mobj& mo) {
    mo.startSound(sfx_boscub);
    spawnFly(mo);
}

void Mobj::spawnFly(Mobj& mo) {
    if (--mo.reactiontime) return; // still flying

    Game* game = mo.m_game;
    auto& map = game->m_map;

    auto targ = Mobj::substNullMobj(mo.target, game);

    // First spawn teleport fog.
    auto fog = game->m_playManager.spawnMobj(targ->x, targ->y, targ->z, MT_SPAWNFIRE);
    fog->startSound(sfx_telept);

    // Randomly select monster to spawn.
    int r = game->m_rng.random(pr_spawnfly);

    MobjType type;

    // Probability distribution (kind of :), decreasing likelihood.
    if (r < 50)
        type = MT_TROOP;
    else if (r < 90)
        type = MT_SERGEANT;
    else if (r < 120)
        type = MT_SHADOWS;
    else if (r < 130)
        type = MT_PAIN;
    else if (r < 160)
        type = MT_HEAD;
    else if (r < 162)
        type = MT_VILE;
    else if (r < 172)
        type = MT_UNDEAD;
    else if (r < 192)
        type = MT_BABY;
    else if (r < 222)
        type = MT_FATSO;
    else if (r < 246)
        type = MT_KNIGHT;
    else
        type = MT_BRUISER;

    auto newmobj = game->m_playManager.spawnMobj(targ->x, targ->y, targ->z, type);

    /* killough 7/18/98: brain friendliness is transferred */
    newmobj->flags = (newmobj->flags & ~MF_FRIEND) | (mo.flags & MF_FRIEND);

    //e6y: monsters spawned by Icon of Sin should not be countable for total killed.
    newmobj->flags |= MF_RESSURECTED;

    // dsda_WatchIconSpawn(newmobj);

    /* killough 8/29/98: add to appropriate thread */
    game->m_playManager.updateThinkerClass(newmobj);

    if (newmobj->lookForTargets(true)) /* killough 9/4/98 */
        newmobj->setState((Statenum)newmobj->info->m_seestate);

    // telefrag anything in this spot
    map.teleportMove(newmobj.get(), newmobj->x, newmobj->y, true); /* killough 8/9/98 */

    // remove self (i.e., cube).
    game->m_playManager.removeMobj(Mobj::ref(&mo));
}

void Mobj::spawn(Mobj& mo) {
    Game* game = mo.m_game;
    if (game->m_compLevel < lxdoom_1_compatibility &&
        !game->m_prboomComp[PC_APPLY_MBF_CODEPOINTERS_TO_ANY_COMPLEVEL].state)
        return;

    if (mo.state->m_misc1) {
        auto newmobj = game->m_playManager.spawnMobj(
            mo.x, mo.y, (mo.state->m_misc2 << FRACBITS) + mo.z, MobjType(mo.state->m_misc1 - 1));

        if (game->hasMBFFeatures() && game->m_comp[comp_friendlyspawn] &&
            !game->m_prboomComp[PC_DO_NOT_INHERIT_FRIENDLYNESS_FLAG_ON_SPAWN].state)
            newmobj->flags = (newmobj->flags & ~MF_FRIEND) | (mo.flags & MF_FRIEND);
    }
}

void Mobj::turn(Mobj& mo) {
    Game* game = mo.m_game;
    if (game->m_compLevel < lxdoom_1_compatibility &&
        !game->m_prboomComp[PC_APPLY_MBF_CODEPOINTERS_TO_ANY_COMPLEVEL].state)
        return;
    mo.angle.m_value += (unsigned int)(((uint64_t)mo.state->m_misc1 << 32) / 360);
}

void Mobj::face(Mobj& mo) {
    Game* game = mo.m_game;
    if (game->m_compLevel < lxdoom_1_compatibility &&
        !game->m_prboomComp[PC_APPLY_MBF_CODEPOINTERS_TO_ANY_COMPLEVEL].state)
        return;

    mo.angle = (unsigned int)(((uint64_t)mo.state->m_misc1 << 32) / 360);
}

void Mobj::scratch(Mobj& mo) {
    Game* game = mo.m_game;
    if (game->m_compLevel < lxdoom_1_compatibility &&
        !game->m_prboomComp[PC_APPLY_MBF_CODEPOINTERS_TO_ANY_COMPLEVEL].state)
        return;

    mo.target && (faceTarget(mo), mo.checkMeleeRange())
        ? mo.state->m_misc2 ? mo.startSound(mo.state->m_misc2) : (void)0,
        mo.target->dealDamage(&mo, &mo, mo.state->m_misc1) : (void)0;
}

void Mobj::playSound(Mobj& mo) {
    Game* game = mo.m_game;
    if (game->m_compLevel < lxdoom_1_compatibility &&
        !game->m_prboomComp[PC_APPLY_MBF_CODEPOINTERS_TO_ANY_COMPLEVEL].state)
        return;

    if (mo.state->m_misc2) {
        game->startSound(nullptr, mo.state->m_misc1);
        return;
    }
    mo.startSound(mo.state->m_misc1);
}

void Mobj::randomJump(Mobj& mo) {
    Game* game = mo.m_game;
    if (game->m_compLevel < lxdoom_1_compatibility &&
        !game->m_prboomComp[PC_APPLY_MBF_CODEPOINTERS_TO_ANY_COMPLEVEL].state)
        return;

    if (game->m_rng.random(pr_randomjump) < mo.state->m_misc2) {
        mo.setState((Statenum)mo.state->m_misc1);
    }
}

void Mobj::lineEffect(Mobj& mo) {
    Game* game = mo.m_game;
    if (game->m_compLevel < lxdoom_1_compatibility &&
        !game->m_prboomComp[PC_APPLY_MBF_CODEPOINTERS_TO_ANY_COMPLEVEL].state) {
        return;
    }

    if (!(mo.intflags & MIF_LINEDONE)) // Unless already used up
    {
        Linedef junk = mo.m_game->m_map.m_linedefs.front(); // Fake linedef set to 1st
        if ((junk.special = (short)mo.state->m_misc1)) // Linedef type
        {
            // [FG] made static
            Player player; // Remember player status
            Player* oldplayer = mo.player; // Remember player status
            mo.player = &player; // Fake player
            player.playerHealth = 100; // Alive player
            junk.special_args[0] = (short)mo.state->m_misc2; // Sector tag for linedef
            if (!game->m_playManager.useSpecialLine(&mo, &junk, 0, false)) // Try using it
                game->m_mapFormat->crossSpecialLine(&junk, 0, &mo, false); // Try crossing it
            if (!junk.special) // If type cleared,
                mo.intflags |= MIF_LINEDONE; // no more for this thing
            mo.player = oldplayer; // Restore player status
        }
    }
}

void Mobj::spawnObject(Mobj& actor) {
    Game* game = actor.m_game;
    if (!game->isMBF21() || !actor.state->m_args[0]) return;

    int type = actor.state->m_args[0] - 1;
    int angle = actor.state->m_args[1];
    int ofs_x = actor.state->m_args[2];
    int ofs_y = actor.state->m_args[3];
    int ofs_z = actor.state->m_args[4];
    int vel_x = actor.state->m_args[5];
    int vel_y = actor.state->m_args[6];
    int vel_z = actor.state->m_args[7];

    // calculate position offsets
    Angle an = actor.angle + (unsigned int)(((int64_t)angle << 16) / 360);
    int fan = an >> ANGLETOFINESHIFT;
    int dx = Fixed::mul(ofs_x, game->m_fineCosine[fan]) - Fixed::mul(ofs_y, game->m_fineSine[fan]);
    int dy = Fixed::mul(ofs_x, game->m_fineSine[fan]) + Fixed::mul(ofs_y, game->m_fineCosine[fan]);

    // spawn it, yo
    auto mo = game->m_playManager.spawnMobj(actor.x + dx, actor.y + dy, actor.z + ofs_z, (MobjType)type);
    if (!mo) return;

    // angle dangle
    mo->angle = an;

    // set velocity
    mo->momx = Fixed::mul(vel_x, game->m_fineCosine[fan]) - Fixed::mul(vel_y, game->m_fineSine[fan]);
    mo->momy = Fixed::mul(vel_x, game->m_fineSine[fan]) + Fixed::mul(vel_y, game->m_fineCosine[fan]);
    mo->momz = vel_z;

    // if spawned object is a missile, set target+tracer
    if (mo->info->m_flags & (MF_MISSILE | MF_BOUNCES)) {
        // if spawner is also a missile, copy 'em
        if (actor.info->m_flags & (MF_MISSILE | MF_BOUNCES)) {
            mo->target = actor.target;
            mo->tracer = actor.tracer;
        }
        // otherwise, set 'em as if a monster fired 'em
        else {
            mo->target = Mobj::ref(&actor);
            mo->tracer = actor.target;
        }
    }
}

void Mobj::monsterProjectile(Mobj& actor) {
    Game* game = actor.m_game;
    if (!game->isMBF21() || !actor.target || !actor.state->m_args[0]) return;

    int type = actor.state->m_args[0] - 1;
    int angle = actor.state->m_args[1];
    int pitch = actor.state->m_args[2];
    int spawnofs_xy = actor.state->m_args[3];
    int spawnofs_z = actor.state->m_args[4];

    faceTarget(actor);
    auto mo = actor.spawnMissile(actor.target.get(), (MobjType)type);
    if (!mo) return;

    // adjust angle
    mo->angle.m_value += (unsigned int)(((int64_t)angle << 16) / 360);
    int an = mo->angle >> ANGLETOFINESHIFT;
    mo->momx = Fixed::mul(mo->info->m_speed, game->m_fineCosine[an]);
    mo->momy = Fixed::mul(mo->info->m_speed, game->m_fineSine[an]);

    // adjust pitch (approximated, using Doom's ye olde
    // finetangent table; same method as monster aim)
    mo->momz += Fixed::mul(mo->info->m_speed, game->degToSlope(pitch));

    // adjust position
    an = (actor.angle - ANG90) >> ANGLETOFINESHIFT;
    mo->x += Fixed::mul(spawnofs_xy, game->m_fineCosine[an]);
    mo->y += Fixed::mul(spawnofs_xy, game->m_fineSine[an]);
    mo->z += spawnofs_z;

    // always set the 'tracer' field, so this pointer
    // can be used to fire seeker missiles at will.
    mo->tracer = actor.target;
}

void Mobj::monsterBulletAttack(Mobj& actor) {
    Game* game = actor.m_game;
    auto& map = game->m_map;
    if (!game->isMBF21() || !actor.target) return;

    int hspread = actor.state->m_args[0];
    int vspread = actor.state->m_args[1];
    int numbullets = actor.state->m_args[2];
    int damagebase = actor.state->m_args[3];
    int damagemod = actor.state->m_args[4];

    faceTarget(actor);
    actor.startSound(actor.info->m_attacksound);

    int aimslope = map.aimLineAttack(&actor, actor.angle, MISSILERANGE, 0);

    for (int i = 0; i < numbullets; i++) {
        int damage = (game->m_rng.random(pr_mbf21) % damagemod + 1) * damagebase;
        int angle = (int)actor.angle + game->m_rng.randomHitscanAngle(pr_mbf21, hspread);
        int slope = aimslope + game->m_rng.randomHitscanSlope(pr_mbf21, vspread);

        map.lineAttack(&actor, angle, MISSILERANGE, slope, damage);
    }
}

void Mobj::monsterMeleeAttack(Mobj& actor) {
    Game* game = actor.m_game;
    auto& map = game->m_map;
    if (!game->isMBF21() || !actor.target) return;

    int damagebase = actor.state->m_args[0];
    int damagemod = actor.state->m_args[1];
    int hitsound = actor.state->m_args[2];
    int range = actor.state->m_args[3];

    if (range == 0) range = actor.info->m_meleerange;

    range += actor.target->info->m_radius - 20 * FRACUNIT;

    faceTarget(actor);
    if (!actor.checkRange(range)) return;

    actor.startSound(hitsound);

    int damage = (game->m_rng.random(pr_mbf21) % damagemod + 1) * damagebase;
    actor.target->dealDamage(&actor, &actor, damage);
}

void Mobj::radiusDamage(Mobj& actor) {
    Game* game = actor.m_game;
    auto& map = game->m_map;
    if (!game->isMBF21() || !actor.state) return;

    map.radiusAttack(&actor, actor.target.get(), actor.state->m_args[0], actor.state->m_args[1], BF_DAMAGESOURCE);
}

void Mobj::noiseAlert(Mobj& actor) {
    Game* game = actor.m_game;
    auto& map = game->m_map;
    if (!game->isMBF21() || !actor.target) return;

    map.noiseAlert(actor.target.get(), &actor);
}

void Mobj::healChase(Mobj& actor) {
    Game* game = actor.m_game;
    auto& map = game->m_map;
    if (!game->isMBF21()) return;

    int state = actor.state->m_args[0];
    int sound = actor.state->m_args[1];

    if (!actor.healCorpse(actor.info->m_radius, (Statenum)state, (SfxEnum)sound)) chase(actor);
}

bool Mobj::seekerMissile(Mobj** seekTarget, Angle thresh, Angle turnMax, bool seekcenter) {
    Game* game = m_game;
    auto& map = game->m_map;

    Mobj* target = *seekTarget;
    if (!target) return false;

    if (!(target->info->m_flags & MF_SHOOTABLE)) {
        *seekTarget = nullptr;
        return false;
    }

    Angle delta;
    int dir = faceMobj(target, &delta);

    if (delta > thresh) {
        delta.m_value >>= 1;
        if (delta > turnMax) delta = turnMax;
    }

    if (dir)
        angle.m_value += delta;
    else
        angle.m_value -= delta;

    angle = angle >> ANGLETOFINESHIFT;
    momx = Fixed::mul(info->m_speed, game->m_fineCosine[angle]);
    momy = Fixed::mul(info->m_speed, game->m_fineSine[angle]);

    if (z + height < target->z || target->z + target->height < z || seekcenter) {
        int dist = approxDistance(target->x - x, target->y - y);
        dist = dist / info->m_speed;
        if (dist < 1) dist = 1;

        if (game->isHexen()) {
            momz = (target->z + (target->height >> 1) - (z + (height >> 1))) / dist;
        } else {
            momz = (target->z + (seekcenter ? target->height / 2 : 0) - z) / dist;
        }
    }

    return true;
}

void Mobj::seekTracer(Mobj& actor) {
    Game* game = actor.m_game;
    auto& map = game->m_map;

    if (!game->isMBF21()) return;

    Angle threshold = Fixed(actor.state->m_args[0]).toAngle();
    Angle maxturnangle = Fixed(actor.state->m_args[1]).toAngle();

    Mobj* old = actor.tracer.get();
    actor.seekerMissile(&old, threshold, maxturnangle, true);
    if (old != actor.tracer.get()) actor.tracer = Mobj::ref(old);
}

void Mobj::findTracer(Mobj& actor) {
    Game* game = actor.m_game;
    auto& map = game->m_map;

    if (!game->isMBF21() || actor.tracer) return;

    Angle fov = Fixed(actor.state->m_args[0]).toAngle();
    int dist = actor.state->m_args[1];

    actor.tracer = Mobj::ref(map.roughTargetSearch(&actor, fov, dist));
}

void Mobj::clearTracer(Mobj& actor) {
    Game* game = actor.m_game;

    if (!game->isMBF21()) return;

    actor.tracer = nullptr;
}

void Mobj::jumpIfHealthBelow(Mobj& actor) {
    Game* game = actor.m_game;

    if (!game->isMBF21()) return;

    int state = actor.state->m_args[0];
    int health = actor.state->m_args[1];

    if (actor.health < health) actor.setState((Statenum)state);
}

void Mobj::jumpIfTargetInSight(Mobj& actor) {
    Game* game = actor.m_game;
    auto& map = game->m_map;

    if (!game->isMBF21() || !actor.target) return;

    int state = actor.state->m_args[0];
    Angle fov = Fixed(actor.state->m_args[1]).toAngle();

    // Check FOV first since it's faster
    if (fov > 0 && !map.checkFov(&actor, actor.target.get(), fov)) return;

    if (map.checkSight(&actor, actor.target.get())) actor.setState((Statenum)state);
}

void Mobj::jumpIfTargetCloser(Mobj& actor) {
    Game* game = actor.m_game;
    auto& map = game->m_map;

    if (!game->isMBF21() || !actor.target) return;

    int state = actor.state->m_args[0];
    int distance = actor.state->m_args[1];

    if (distance > approxDistance(actor.x - actor.target->x, actor.y - actor.target->y))
        actor.setState((Statenum)state);
}

void Mobj::jumpIfTracerInSight(Mobj& actor) {
    Game* game = actor.m_game;
    auto& map = game->m_map;

    if (!game->isMBF21() || !actor.tracer) return;

    int state = actor.state->m_args[0];
    Angle fov = Fixed(actor.state->m_args[1]).toAngle();

    // Check FOV first since it's faster
    if (fov > 0 && !map.checkFov(&actor, actor.tracer.get(), fov)) return;

    if (map.checkSight(&actor, actor.tracer.get())) actor.setState((Statenum)state);
}

void Mobj::jumpIfTracerCloser(Mobj& actor) {
    Game* game = actor.m_game;
    auto& map = game->m_map;

    if (!game->isMBF21() || !actor.tracer) return;

    int state = actor.state->m_args[0];
    int distance = actor.state->m_args[1];

    if (distance > approxDistance(actor.x - actor.tracer->x, actor.y - actor.tracer->y))
        actor.setState((Statenum)state);
}

void Mobj::jumpIfFlagsSet(Mobj& actor) {
    Game* game = actor.m_game;

    if (!game->isMBF21()) return;

    int state = actor.state->m_args[0];
    uint64_t flags = actor.state->m_args[1];
    uint64_t flags2 = actor.state->m_args[2];

    if ((actor.flags & flags) == flags && (actor.flags2 & flags2) == flags2) actor.setState((Statenum)state);
}

void Mobj::addFlags(Mobj& actor) {
    Game* game = actor.m_game;
    auto& map = game->m_map;

    if (!game->isMBF21()) return;

    uint64_t flags = actor.state->m_args[0];
    uint64_t flags2 = actor.state->m_args[1];

    bool update_blockmap = ((flags & MF_NOBLOCKMAP) && !(actor.flags & MF_NOBLOCKMAP)) ||
        ((flags & MF_NOSECTOR) && !(actor.flags & MF_NOSECTOR));

    if (update_blockmap) actor.unlinkFromPosition();

    actor.flags |= flags;
    actor.flags2 |= flags2;

    if (update_blockmap) actor.linkFromPosition();
}

void Mobj::removeFlags(Mobj& actor) {
    Game* game = actor.m_game;
    auto& map = game->m_map;

    if (!game->isMBF21()) return;

    uint64_t flags = actor.state->m_args[0];
    uint64_t flags2 = actor.state->m_args[1];

    bool update_blockmap = ((flags & MF_NOBLOCKMAP) && (actor.flags & MF_NOBLOCKMAP)) ||
        ((flags & MF_NOSECTOR) && (actor.flags & MF_NOSECTOR));

    if (update_blockmap) actor.unlinkFromPosition();

    actor.flags &= ~flags;
    actor.flags2 &= ~flags2;

    if (update_blockmap) actor.linkFromPosition();
}

void Mobj::nightmareRespawn() {
    Fixed x;
    Fixed y;
    Fixed z;
    Sector* sec;
    Thing* mthing;

    x = this->spawnpoint.x;
    y = this->spawnpoint.y;

    /* haleyjd: stupid nightmare respawning bug fix
   *
   * 08/09/00: compatibility added, time to ramble :)
   * This fixes the notorious nightmare respawning bug that causes monsters
   * that didn't spawn at level startup to respawn at the point (0,0)
   * regardless of that point's nature. SMMU and Eternity need this for
   * script-spawned things like Halif Swordsmythe, as well.
   *
   * cph - copied from eternity, alias comp_respawnfix
   */
    if (!m_game->m_comp[comp_respawn] && !x && !y) {
        // spawnpoint was zeroed out, so use point of death instead
        x = this->x;
        y = this->y;
    }

    // something is occupying its position?

    if (!m_game->m_map.checkPosition(this, x, y)) return; // no respwan

    // spawn a teleport fog at old spot
    // because of removal of the body?

    auto mo = m_game->m_playManager.spawnMobj(
        this->x, this->y, this->subsector->sector->floorheight + m_game->m_telefogHeight, m_game->m_mtTfog);

    // initiate teleport sound

    m_game->startSound(mo.get(), m_game->m_sfxTelept);

    // spawn a teleport fog at the new spot

    sec = m_game->pointInSector(x, y);

    mo = m_game->m_playManager.spawnMobj(x, y, sec->floorheight + m_game->m_telefogHeight, m_game->m_mtTfog);

    m_game->startSound(mo.get(), m_game->m_sfxTelept);

    // spawn the new monster

    mthing = &this->spawnpoint;
    if (this->info->m_flags & MF_SPAWNCEILING)
        z = ONCEILINGZ;
    else
        z = ONFLOORZ;

    // inherit attributes from deceased one

    mo = m_game->m_playManager.spawnMobj(x, y, z, this->type);
    mo->spawnpoint = this->spawnpoint;
    mo->angle = ANG45 * (mthing->angle / 45);
    mo->index = this->index;

    // "bug" in the respawn code for heretic
    // the chicken's return type is stored in special2.i
    // that value didn't exist in doom so is left uninitialized on respawn
    // we have to set this to the MT zero value for heretic
    if (m_game->isHeretic() && mo->type == HERETIC_MT_CHICKEN) mo->special2.i = HERETIC_MT_ZERO;

    if (m_game->isHexen() && mo->type == HEXEN_MT_PIG) mo->special2.i = HEXEN_MT_ZERO;

    if (mthing->options & MTF_AMBUSH) mo->flags |= MF_AMBUSH;

    /* killough 11/98: transfer friendliness from deceased */
    mo->flags = (mo->flags & ~MF_FRIEND) | (this->flags & MF_FRIEND);
    mo->flags = mo->flags | MF_RESSURECTED; //e6y

    mo->reactiontime = 18;

    // remove the old monster,

    m_game->m_playManager.removeMobj(Mobj::ref(this));
}

bool Mobj::isInvisible() const {
    return isTeleportDestination() || type == MT_BOSSTARGET || flags & MF_NOSECTOR ||
        (player && player->mo.get() == this) || flags2 & MF2_DONTDRAW;
}

void Mobj::updateGpuData() {
    bool applyVerticalOffset =
        (!(this->flags & (doom::MF_SPAWNCEILING | doom::MF_FLOAT | doom::MF_MISSILE | doom::MF_NOGRAVITY)) &&
         !(this->flags & doom::MF_CORPSE && this->tics == -1));

    auto& spriteRanges = WadManager::get()->getSpriteGPUData(*m_game).spriteRanges;

    m_gpuData.m_position = {this->x.toFloat(), this->z.toFloat(), this->y.toFloat()};
    m_gpuData.m_angleInt = this->angle;
    m_gpuData.m_sectorIndex = this->m_sectorIndex;
    m_gpuData.m_frameIndex = spriteRanges[this->spritenum] + (this->frame & doom::FF_FRAMEMASK);
    m_gpuData.m_flags = this->frame & doom::FF_FULLBRIGHT ? InstanceData::Fullbright : 0;
    m_gpuData.m_flags |= applyVerticalOffset ? InstanceData::ApplyVerticalOffset : 0;
}

}