#include "play_manager.hpp"
#include "cast.hpp"
#include "control_scroll.hpp"
#include "doom/game.hpp"
#include "doom/map_format.hpp"
#include "doom/map_types.hpp"
#include "doom/play/ceiling.hpp"
#include "doom/play/door.hpp"
#include "doom/play/elevator.hpp"
#include "doom/play/lights.hpp"
#include "doom/play/map.hpp"
#include "doom/play/plat.hpp"
#include "doom/play/floor.hpp"
#include "doom/play/thinker.hpp"
#include "doom/specials.hpp"
#include "doom/type.hpp"
#include "wad_manager.hpp"

#include <array>
#include <functional>
#include <memory>

namespace doom {

void PlayManager::tick() {
    m_game->m_map.mapStart();
    for (auto& pinfo : m_game->m_playerInfo) {
        if (!pinfo.m_player || !pinfo.m_inGame)
            continue;
        pinfo.m_player->playerThink();
    }

    runThinkers();
    updateSpecials();
    m_game->m_map.mapEnd();

    // static std::vector<size_t> rngCallsPerFrame;
    // if(rngCallsPerFrame.empty()) {
    //     std::ifstream file("rng.bin", std::ios::binary);
    //     file.seekg(0, std::ios::end);
    //     size_t size = file.tellg();
    //     file.seekg(0, std::ios::beg);
    //     rngCallsPerFrame.resize(size / sizeof(size_t));
    //     file.read((char*)rngCallsPerFrame.data(), size);
    // }

    // if(m_levelTime < rngCallsPerFrame.size()) {
    //     size_t ctf = rngCallsPerFrame[m_levelTime];
    //     if(ctf != m_game->m_rng.m_callsThisFrame) {
    //         spdlog::error("AAA");
    //     }
    // }

    if(m_game->m_rng.m_callsThisFrame > 0) {
        m_game->m_rng.m_callsThisFrame = 0;
    }

    m_levelTime++;
}

void PlayManager::runThinkers() {
    for (size_t i = 0; i < m_thinkers[th_all].size(); i++) {
        auto& thinker = m_thinkers[th_all][i];
        if (thinker->isMarkedForDeletion()) {
            continue;
        }
        thinker->think();
    }

    cleanThinkers();
}

void PlayManager::cleanThinkers() {
    for (auto& tclass : m_thinkers) {
        std::erase_if(tclass, [](auto& t) { return t->isMarkedForDeletion(); });
    }
}

void PlayManager::addThinker(std::shared_ptr<Thinker> thinker) {
    m_thinkers[th_all].push_back(thinker);
    updateThinkerClass(thinker);
}

void PlayManager::updateThinkerClass(std::shared_ptr<Thinker> thinker) {
    ThinkerClass tclass = th_misc;
    if (thinker->isMarkedForDeletion())
        tclass = th_delete;
    else if (auto mobj = dyn_cast<Mobj>(thinker);
             mobj && (mobj->health > 0 && mobj->flags & MF_COUNTKILL || mobj->type == MT_SKULL)) {
        tclass = mobj->flags & MF_FRIEND ? th_friends : th_enemies;
    }

    assert(thinker->getClass() != th_all);
    if (thinker->getClass() != th_null) {
        std::erase(m_thinkers[thinker->getClass()], thinker);
    }

    assert(tclass != th_all);
    thinker->setClass(tclass);
    m_thinkers[tclass].push_back(thinker);
}

void PlayManager::removeThinker(std::shared_ptr<Thinker> thinker) {
    thinker->markForDeletion();
    updateThinkerClass(thinker);
}

void PlayManager::spawnMobj(std::shared_ptr<Mobj> mobj, Fixed x, Fixed y, Fixed z, MobjType type) {
    MobjInfo* info = &m_game->m_mobjInfo[type];

    mobj->type = type;
    mobj->info = info;
    mobj->x = x;
    mobj->y = y;
    mobj->radius = info->m_radius;
    mobj->height = info->m_height; // phares
    mobj->flags = info->m_flags;
    mobj->flags2 = info->m_flags2;
    if (info->m_flags2 != 0) {
        int a = 1 + 1;
    }
    if (m_game->isRaven())
        mobj->damage = info->m_damage;

    /* killough 8/23/98: no friends, bouncers, or touchy things in old demos */
    if (!m_game->hasMBFFeatures())
        mobj->flags &= ~(MF_BOUNCES | MF_FRIEND | MF_TOUCHY);
    else if (type == m_game->m_mtPlayer) { // Except in old demos, players
        mobj->flags |= MF_FRIEND; // are always friends.
    }

    if (m_game->m_mapInfoManager.flags & MI_PASSOVER && mobj->flags & MF_SOLID)
        mobj->flags2 |= MF2_PASSMOBJ;

    mobj->health = mobj->getSpawnHealth();

    if (!(m_game->m_skillInfo->flags & SI_INSTANT_REACTION))
        mobj->reactiontime = info->m_reactiontime;

    if (type != m_game->m_zmtAmbientSound)
        mobj->lastlook = m_game->m_rng.random(pr_lastlook) % m_game->m_maxPlayers;

    // do not set the state with P_SetMobjState,
    // because action routines can not be called yet

    State* st = &m_game->m_states[info->m_spawnstate];

    mobj->state = st;
    mobj->tics = st->m_tics;
    mobj->spritenum = st->m_sprite;
    mobj->frame = st->m_frame;

    // set subsector and/or block links

    // P_SetThingPosition (mobj);
    mobj->linkFromPosition();

    mobj->dropoffz = /* killough 11/98: for tracking dropoffs */
        mobj->floorz = mobj->subsector->sector->floorheight;
    mobj->ceilingz = mobj->subsector->sector->ceilingheight;

    if (z == ONFLOORZ) {
        mobj->z = mobj->floorz;
    } else if (z == ONCEILINGZ) {
        mobj->z = mobj->ceilingz - mobj->height;
    }
    // else if (raven && z == FLOATRANDZ)
    // {
    //     fixed_t space;

    //     space = ((mobj->ceilingz) - (mobj->height)) - mobj->floorz;
    //     if (space > 48 * FRACUNIT)
    //     {
    //     space -= 40 * FRACUNIT;
    //     mobj->z =
    //         ((space * P_Random(pr_heretic)) >> 8) + mobj->floorz + 40 * FRACUNIT;
    //     }
    //     else
    //     {
    //     mobj->z = mobj->floorz;
    //     }
    // }
    // else if (hexen && mobj->flags2 & MF2_FLOATBOB)
    // {
    //     mobj->z = mobj->floorz + z;     // artifact z passed in as height
    // }
    else {
        mobj->z = z;
    }

    // if (hexen)
    // {
    //     if (mobj->flags2 & MF2_FOOTCLIP
    //         && P_GetThingFloorType(mobj) >= FLOOR_LIQUID
    //         && mobj->z == mobj->subsector->sector->floorheight)
    //     {
    //     mobj->floorclip = 10 * FRACUNIT;
    //     }
    //     else
    //     {
    //     mobj->floorclip = 0;
    //     }
    // }
    // else
    // {
    // if (mobj->flags2 & MF2_FOOTCLIP
    //     && P_GetThingFloorType(mobj) != FLOOR_SOLID
    //     && mobj->floorz == mobj->subsector->sector->floorheight)
    // {
    //     mobj->flags2 |= MF2_FEETARECLIPPED;
    // }
    // else
    // {
    //     mobj->flags2 &= ~MF2_FEETARECLIPPED;
    // }
    // }

    mobj->PrevX = mobj->x;
    mobj->PrevY = mobj->y;
    mobj->PrevZ = mobj->z;

    // mobj->thinker.function = P_MobjThinker;

    //e6y
    mobj->friction = ORIG_FRICTION; // phares 3/17/98
    mobj->gravity = m_game->m_mapInfoManager.gravity;
    mobj->alpha = 1.f;
    mobj->index = -1;

    mobj->target = mobj->tracer = mobj->lastenemy = nullptr;
    addThinker(mobj);
    if (!((mobj->flags ^ MF_COUNTKILL) & (MF_FRIEND | MF_COUNTKILL))) {
        m_game->m_totalLive++;
    }

    if (type != m_game->m_mtPlayer) {
        // we do this in spawn player function otherwise
        if (m_game->m_addMobjCallback)
            m_game->m_addMobjCallback(mobj.get());
    }
    m_game->m_mobjList.push_back(mobj);
}

static int typeToPlayer(short type) {
    if (type <= 4 && type > 0)
        return type - 1;
    // if (map_format.hexen && type >= 9100 && type <= 9103) return 4 + type - 9100;
    return -1;
}

bool PlayManager::isTypeMatch(unsigned doomednum, int type) {
    return (unsigned)m_game->m_mobjInfo[type].m_doomednum == doomednum &&
        m_game->m_mobjInfo[type].m_visibility & m_game->m_mapFormat->visibility;
}

MobjType PlayManager::findDoomedNum(short type) {
    struct Hash {
        int first, next;
    };
    static std::vector<Hash> hash;

    if (hash.empty()) {
        hash.resize(m_game->m_mobjInfo.size());

        for (size_t i = 0; i < m_game->m_mobjInfo.size(); i++) {
            hash[i].first = m_game->m_mobjInfo.size();
        }

        for (size_t i = m_game->m_mobjTypeZero; i < m_game->m_mobjInfo.size(); i++) {
            if (m_game->m_mobjInfo[i].m_doomednum != -1) {
                unsigned h = (unsigned)m_game->m_mobjInfo[i].m_doomednum % m_game->m_mobjInfo.size();
                hash[i].next = hash[h].first;
                hash[h].first = i;
            }
        }
    }

    int i = hash[type % m_game->m_mobjInfo.size()].first;
    while (i < m_game->m_mobjInfo.size() && !isTypeMatch(type, i)) {
        i = hash[i].next;
    }

    return (MobjType)i;
}

bool PlayManager::shouldSpawnMapThing(int options) {
    unsigned int spawnMask;

    bool spawnMulti = m_game->m_skillInfo->flags & SI_SPAWN_MULTI;

    if (m_game->m_mapFormat->hexen) {
        // Check current game type with spawn flags
        if (m_game->m_netGame == false) {
            spawnMask = MTF_GSINGLE;
            if (spawnMulti)
                spawnMask |= MTF_GCOOP;
        } else if (m_game->m_deathmatch) {
            spawnMask = MTF_GDEATHMATCH;
        } else {
            spawnMask = MTF_GCOOP;
        }

        if (!(options & spawnMask))
            return false;
    } else {
        /* jff "not single" thing flag */
        if (!spawnMulti && !m_game->m_netGame && options & MTF_NOTSINGLE)
            return false;

        //jff 3/30/98 implement "not deathmatch" thing flag
        if (m_game->m_netGame && m_game->m_deathmatch && options & MTF_NOTDM)
            return false;

        //jff 3/30/98 implement "not cooperative" thing flag
        if ((spawnMulti || m_game->m_netGame) && !m_game->m_deathmatch && options & MTF_NOTCOOP)
            return false;
    }

    // check for appropriate skill level
    if (m_game->m_skillInfo->spawn_filter == 1       ? !(options & MTF_SKILL1)
            : m_game->m_skillInfo->spawn_filter == 2 ? !(options & MTF_SKILL2)
            : m_game->m_skillInfo->spawn_filter == 3 ? !(options & MTF_SKILL3)
            : m_game->m_skillInfo->spawn_filter == 4 ? !(options & MTF_SKILL4)
                                                    : !(options & MTF_SKILL5)) {
        return false;
    }

    if (m_game->isHexen()) {
        static unsigned int classFlags[] = {0, // null class
                                            MTF_FIGHTER,
                                            MTF_CLERIC,
                                            MTF_MAGE};

        // Check current character classes with spawn flags
        if (m_game->m_netGame == false) {
            // Single player
            if ((options & classFlags[m_game->m_playerInfo[0].m_class]) == 0) {
                // Not for current class
                return false;
            }
        } else if (m_game->m_deathmatch == false) {
            // Cooperative
            spawnMask = 0;
            for (int i = 0; i < m_game->m_maxPlayers; i++) {
                if (m_game->m_playerInfo[i].m_inGame) {
                    spawnMask |= classFlags[m_game->m_playerInfo[i].m_class];
                }
            }
            if ((options & spawnMask) == 0) {
                return false;
            }
        }
    }

    return true;
}

bool PlayManager::shouldSpawnPlayer(const Thing& thing) {
    return !m_game->m_deathmatch &&
        (m_game->m_mapFormat->zdoom ?
                                    // thing.special_args[0] == leave_data.position : TODO
             true
                                    : !thing.special_args[0]);
}

void PlayManager::trySpawnPlayer(const Thing& thing, int player) {
    Thing& playerStart = m_game->m_playerStarts[thing.special_args[0]][player];
    playerStart = thing;
    playerStart.type = player + 1;

    /* cph 2006/07/24 - use the otherwise-unused options field to flag that
    * this start is present (so we know which elements of the array are filled
    * in, in effect). Also note that the call below to P_SpawnPlayer must use
    * the playerstarts version with this field set */
    playerStart.options = 1;

    if (shouldSpawnPlayer(thing)) {
        spawnPlayer(playerStart, player);
    }
}

void PlayManager::spawnPlayer(const Thing& mthing, int player) {
    // e6y
    // playeringame overflow detection
    // it detects and emulates overflows on vex6d.wad\bug_wald(toke).lmp, etc.
    // http://www.doom2.net/doom2/research/runningbody.zip
    // if (PlayeringameOverrun(mthing))
    //     return;

    // not playing?

    if (!m_game->m_playerInfo[player].m_inGame)
        return;

    /* cph 2001/08/14 - use the options field of memorised player starts to
    * indicate whether the start really exists in the level.
    */
    if (!mthing.options) {
        throw std::runtime_error("P_SpawnPlayer: attempt to spawn player at unavailable start point");
    }

    Fixed x = mthing.x;
    Fixed y = mthing.y;
    Fixed z = ONFLOORZ;

    std::shared_ptr<Player> pptr = nullptr;

    // if (hexen)
    // {
    //     if (randomclass && deathmatch)
    //     {
    //     p->pclass = 1 + P_Random(pr_hexen) % 3;
    //     if (p->pclass == PlayerClass[mthing->type - 1])
    //     {
    //         p->pclass = 1 + ((p->pclass + 1) % 3);
    //     }
    //     PlayerClass[mthing->type - 1] = p->pclass;
    //     SB_SetClassData();
    //     }
    //     else
    //     {
    //     p->pclass = PlayerClass[mthing->type - 1];
    //     }
    //     switch (p->pclass)
    //     {
    //     case PCLASS_FIGHTER:
    //         mobj = P_SpawnMobj(x, y, z, HEXEN_MT_PLAYER_FIGHTER);
    //         break;
    //     case PCLASS_CLERIC:
    //         mobj = P_SpawnMobj(x, y, z, HEXEN_MT_PLAYER_CLERIC);
    //         break;
    //     case PCLASS_MAGE:
    //         mobj = P_SpawnMobj(x, y, z, HEXEN_MT_PLAYER_MAGE);
    //         break;
    //     default:
    //         I_Error("P_SpawnPlayer: Unknown class type");
    //         return;
    //     }
    // }
    // else
    pptr = spawnMobj<Player>(x, y, z, m_game->m_mtPlayer);

    m_game->m_playerInfo[player].m_player = pptr.get();
    m_game->m_playerInfo[player].m_mo = pptr.get();

    m_game->playerReborn(player);

    if (m_game->m_mapInfoManager.flags & MI_USE_PLAYER_START_Z)
        pptr->z += mthing.height;

    // if (map_format.zdoom)
    //     P_AdjustZLimits(mobj);

    // set color translations for player sprites
    // if (hexen)
    // {
    //     if (p->pclass == PCLASS_FIGHTER && (mthing->type == 1 || mthing->type == 3))
    //     {
    //     // The first type should be blue, and the third should be the
    //     // Fighter's original gold color
    //     if (mthing->type == 1)
    //     {
    //         mobj->flags |= MF_TRANSLATION2;
    //     }
    //     }
    //     else if (mthing->type > 1)
    //     {                           // Set color translation bits for player sprites
    //     mobj->flags |= (mthing->type - 1) << MF_TRANSSHIFT;
    //     }
    // }
    // else
    // pptr->flags |= playernumtotrans[n]<<MF_TRANSSHIFT;

    // if (leave_data.flags & LF_SET_ANGLE)
    //     pptr->angle = leave_data.angle;
    // else
    pptr->angle = ANG45 * (mthing.angle / 45);

    pptr->player = pptr.get();
    // pptr->health     = p->health;
    pptr->prev_viewangle = pptr->angle;

    // pptr->mo            = mobj;
    pptr->viewheight = m_game->m_viewHeight;

    // setup gun psprite

    pptr->setupPsprites();

    // give all cards in death match mode

    if (m_game->m_deathmatch) {
        for (size_t i = 0; i < NUMCARDS; i++) {
            pptr->cards[i] = true;
        }
        if (pptr.get() == m_game->m_playerInfo[m_game->m_consolePlayer].m_player) {
            pptr->ravenkeys = 7;
        }
    } else if (pptr.get() == m_game->m_playerInfo[m_game->m_consolePlayer].m_player && !m_game->isHexen()) {
        pptr->ravenkeys = 0;
    }

    if (m_game->m_addMobjCallback)
        m_game->m_addMobjCallback(pptr.get());

    // R_SmoothPlaying_Reset(p); // e6y
}

void PlayManager::removeMobj(std::shared_ptr<Mobj> mobj) {
    if (m_game->isRaven()) { // so short, just putting it here
        // if (m_game->isHexen()) {
        //     // Remove from creature queue
        //     if (mobj->flags & MF_COUNTKILL && mobj->flags & MF_CORPSE) {
        //         A_DeQueueCorpse(mobj);
        //     }
        // }

        // if (m_game->m_mapFormat->thing_id && mobj->tid) {
        //     m_game->m_mapFormat->removeMobjhingId(mobj.get());
        // }

        mobj->unlinkFromPosition();
        if (m_game->m_map.m_sectorList) {
            SecNode::deleteSecNodeList(m_game->m_map.m_sectorList);
            m_game->m_map.m_sectorList = nullptr;
        }

        // S_StopSound(mobj);
        removeThinker(mobj);
        if (m_game->m_removeMobjCallback)
            m_game->m_removeMobjCallback(mobj.get());
        std::erase(m_game->m_mobjList, mobj);
        return;
    }

    // if ((mobj->flags & MF_SPECIAL)
    //     && !(mobj->flags & MF_DROPPED)
    //     && (mobj->type != MT_INV)
    //     && (mobj->type != MT_INS)) {
    //     itemrespawnque[iquehead] = mobj->spawnpoint;
    //     itemrespawntime[iquehead] = leveltime;
    //     iquehead = (iquehead+1)&(ITEMQUESIZE-1);

    //     // lose one off the end?

    //     if (iquehead == iquetail)
    //     iquetail = (iquetail+1)&(ITEMQUESIZE-1);
    // }

    // if (m_game->m_mapFormat->thing_id && mobj->tid) {
    //     m_game->m_mapFormat->removeMobjhingId(mobj.get());
    // }

    // unlink from sector and block lists

    mobj->unlinkFromPosition();

    // Delete all nodes on the current sector_list               phares 3/16/98

    if (m_game->m_map.m_sectorList) {
        SecNode::deleteSecNodeList(m_game->m_map.m_sectorList);
        m_game->m_map.m_sectorList = nullptr;
    }

    // stop any playing sound

    // [FG] removed map objects may finish their sounds
    // if (full_sounds)
    //     S_UnlinkSound(mobj);
    // else
    //     S_StopSound(mobj);

    // killough 11/98:
    //
    // Remove any references to other mobjs.
    //
    // Older demos might depend on the fields being left alone, however,
    // if multiple thinkers reference each other indirectly before the
    // end of the current tic.
    // CPhipps - only leave dead references in old demos; I hope lxdoom_1 level
    // demos are rare and don't rely on this. I hope.

    if (m_game->m_compLevel >= lxdoom_1_compatibility || m_game->allowIncompatibility()) {
        mobj->target = nullptr;
        mobj->tracer = nullptr;
        mobj->lastenemy = nullptr;
    }

    removeThinker(mobj);
    if (m_game->m_removeMobjCallback)
        m_game->m_removeMobjCallback(mobj.get());
    std::erase(m_game->m_mobjList, mobj);
}

std::shared_ptr<Mobj> PlayManager::spawnMapThing(const Thing& mthing) {
    MobjType type;
    short thingtype = mthing.type;
    int options = mthing.options;
    int idenNum = 0;

    auto spawnIt = [&]() {
        // if (heretic && i == HERETIC_MT_WMACE) {
        //     P_AddMaceSpot(mthing);
        //     return NULL;
        // }

        Fixed x = mthing.x;
        Fixed y = mthing.y;
        Fixed z;

        if (m_game->m_mobjInfo[type].m_flags & MF_SPAWNCEILING) {
            z = ONCEILINGZ;
        } else if (m_game->m_mobjInfo[type].m_flags2 & MF2_SPAWNFLOAT) {
            z = FLOATRANDZ;
        }
        // else if (hexen && m_game->m_mobjInfo[type].m_flags2 & MF2_FLOATBOB) {
        //     z = mthing.height;
        // }
        else {
            z = ONFLOORZ;
        }

        // if (hexen && i == HEXEN_MT_ZLYNCHED_NOHEART) {
        //     P_SpawnMobj(x, y, ONFLOORZ, HEXEN_MT_BLOODPOOL);
        // }

        auto mobj = spawnMobj<Mobj>(x, y, z, type);

        if (!(mobj->flags & MF_FRIEND) &&
            // options & (map_format.zdoom ? MTF_FRIENDLY : MTF_FRIEND) &&
            options & MTF_FRIEND && m_game->hasMBFFeatures()) {
            mobj->flags |= MF_FRIEND; // killough 10/98:
            updateThinkerClass(mobj); // transfer friendliness flag

            // Friends can have a different spawn health
            mobj->health = mobj->getSpawnHealth();
        }

        if (mthing.health != FRACUNIT) {
            if (mthing.health < 0)
                mobj->health = -mthing.health >> FRACBITS;
            else
                mobj->health = Fixed::mul(mobj->health, mthing.health);
        }

        if (mthing.gravity != FRACUNIT) {
            if (mthing.gravity < 0)
                mobj->gravity = -mthing.gravity;
            else
                mobj->gravity = Fixed::mul(m_game->m_mapInfoManager.gravity, mthing.gravity);
        }

        mobj->alpha = mthing.alpha;
        // if (mobj->alpha < 1.f) {
        //     mobj->tranmap = dsda_TranMap(utils::floatToPercent(mobj->alpha));
        // }
        // else {
        mobj->tranmap = nullptr;
        // }

        mobj->spawnpoint = mthing; // heretic_note: this is only done with totalkills++ in heretic
        // mobj->index = index;//e6y
        mobj->iden_nums = idenNum;

        if (m_game->m_mapFormat->hexen) {
            if (z == ONFLOORZ) {
                mobj->z += mthing.height;
            } else if (z == ONCEILINGZ) {
                mobj->z -= mthing.height;
            }

            // if (m_game->m_mapFormat->zdoom) {
            //     P_AdjustZLimits(mobj);
            // }

            mobj->tid = mthing.tid;
            mobj->special = mthing.special;
            mobj->special_args[0] = mthing.special_args[0];
            mobj->special_args[1] = mthing.special_args[1];
            mobj->special_args[2] = mthing.special_args[2];
            mobj->special_args[3] = mthing.special_args[3];
            mobj->special_args[4] = mthing.special_args[4];
        }

        if (mobj->flags2 & MF2_FLOATBOB) {
            // Seed random starting index for bobbing motion
            mobj->health = m_game->m_rng.random(pr_heretic);
            if (m_game->isHexen())
                mobj->special1.i = mthing.height;
        }

        if (mobj->tics > 0) {
            mobj->tics = 1 + (m_game->m_rng.random(pr_spawnthing) % mobj->tics);
        }

        if (m_game->m_mapFormat->zdoom) {
            if (options & MTF_TRANSLUCENT) {
                mobj->flags |= MF_TRANSLUCENT;
            }

            if (options & MTF_INVISIBLE) {
                mobj->unlinkFromPosition();
                mobj->flags |= MF_NOSECTOR;
                mobj->linkFromPosition();
            }

            //     if (options & MTF_COUNTSECRET)
            //     P_AddMobjSecret(mobj);
        }

        /* killough 7/20/98: exclude friends */
        if (!((mobj->flags ^ MF_COUNTKILL) & (MF_FRIEND | MF_COUNTKILL))) {
            m_game->m_totalKills++;
        }

        if (mobj->flags & MF_COUNTITEM) {
            m_game->m_totalItems++;
        }

        if (m_game->m_mapFormat->hexen) {
            if (mobj->flags & MF_COUNTKILL) {
                // Quantize angle to 45 degree increments
                mobj->angle = ANG45 * (mthing.angle / 45);
            } else {
                // Scale angle correctly (source is 0..359)
                mobj->angle = ((mthing.angle << 8) / 360) << 24;
            }
        } else {
            mobj->angle = ANG45 * (mthing.angle / 45);
        }

        if (options & MTF_AMBUSH) {
            mobj->flags |= MF_AMBUSH;
        }

        // if (map_format.hexen && mthing.options & MTF_DORMANT)
        // {
        //     mobj->flags2 |= MF2_DORMANT;
        //     if (hexen && mobj->type == HEXEN_MT_ICEGUY)
        //     {
        //         P_SetMobjState(mobj, HEXEN_S_ICEGUY_DORMANT);
        //     }
        //     mobj->tics = -1;
        // }

        // if (!raven && thingtype == 14064)
        // {
        //     dsda_SpawnAmbientSource(mobj);
        // }

        return mobj;
    };

    if (!m_game->isHexen()) {
        switch (thingtype) {
        case 0:
        case DEN_PLAYER5:
        case DEN_PLAYER6:
        case DEN_PLAYER7:
        case DEN_PLAYER8:
            return nullptr;
        }
    }

    // killough 11/98: clear flags unused by Doom
    //
    // We clear the flags unused in Doom if we see flag mask 256 set, since
    // it is reserved to be 0 under the new scheme. A 1 in this reserved bit
    // indicates it's a Doom wad made by a Doom editor which puts 1's in
    // bits that weren't used in Doom (such as HellMaker wads). So we should
    // then simply ignore all upper bits.

    if (!m_game->m_mapFormat->hexen &&
        (m_game->hasDemoCompatibility() || (m_game->m_compLevel >= lxdoom_1_compatibility && options & MTF_RESERVED))) {
        // if (!demo_compatibility) { // cph - Add warning about bad thing flags
        //     lprintf(LO_WARN, "P_SpawnMapThing: correcting bad flags (%u) (thing type %d)\n", options, thingtype);
        // }
        options &= MTF_SKILL1 | MTF_SKILL2 | MTF_SKILL3 | MTF_SKILL4 | MTF_SKILL5 | MTF_AMBUSH | MTF_NOTSINGLE;
    }

    // count deathmatch start positions

    // doom2.exe has at most 10 deathmatch starts
    if (thingtype == 11) {
        if (m_game->hasCompatibility() && m_deathmatchStarts.size() >= 10) {
            return nullptr;
        } else {
            // 1/11/98 killough -- new code removes limit on deathmatch starts:
            m_deathmatchStarts.push_back(mthing);
            return nullptr;
        }
    }

    // if (PO_Detect(mthing->type)) {
    //     return NULL;
    // }

    // check for players specially
    int player = typeToPlayer(thingtype);
    if (player >= 0) {
        if (m_game->m_mapInfoManager.flags & MI_FILTER_STARTS)
            if (!shouldSpawnMapThing(options))
                return NULL;

        Player* pptr = m_game->m_playerInfo[player].m_player;
        // killough 7/19/98: Marine's best friend :)
        if (!m_game->m_netGame && player > 0 && player <= m_game->m_dogs &&
            !pptr->secretcount) { // use secretcount to avoid multiple dogs in case of multiple starts
            pptr->secretcount = 1;

            int i;
            // killough 10/98: force it to be a friend
            options |= (m_game->m_mapFormat->zdoom ? MTF_FRIENDLY : MTF_FRIEND);
            if (m_game->m_dehManager.getHelperThing() != -1) // haleyjd 9/22/99: deh substitution
            {
                int type = m_game->m_dehManager.getHelperThing() - 1;
                if (type >= 0 && type < m_game->m_mobjInfo.size()) {
                    i = type;
                } else {
                    // doom_printf("Invalid value %i for helper, ignored.", HelperThing);
                    i = MT_DOGS;
                }
            } else {
                i = MT_DOGS;
            }
            return spawnIt();
        }

        trySpawnPlayer(mthing, player);

        return nullptr;
    }

    // MAP_FORMAT_TODO: need to verify heretic types
    // if (m_game->isHeretic())
    // {
    //     // Ambient sound sequences
    //     if (mthing->type >= 1200 && mthing->type < 1300)
    //     {
    //     P_AddAmbientSfx(mthing->type - 1200);
    //     return NULL;
    //     }

    //     // Check for boss spots
    //     if (mthing->type == 56)     // Monster_BossSpot
    //     {
    //     P_AddBossSpot(mthing->x, mthing->y,
    //                     ANG45 * (mthing->angle / 45));
    //     return NULL;
    //     }
    // }

    // if (map_format.hexen)
    // {
    //     if (mthing->type >= 1400 && mthing->type < 1410)
    //     {
    //     R_PointInSector(
    //         mthing->x, mthing->y
    //     )->seqType = mthing->type - 1400;
    //     return NULL;
    //     }
    // }

    if (!shouldSpawnMapThing(options)) {
        return nullptr;
    }

    if (!m_game->isRaven() && thingtype >= 14001 && thingtype <= 14064) {
        idenNum = thingtype - 14000; // Ambient sound id
        thingtype = 14064; // ZMT_AMBIENTSOUND
    }

    if (!m_game->isRaven() && thingtype == 14065) {
        idenNum = mthing.special_args[0]; // Ambient sound id
        thingtype = 14064; // ZMT_AMBIENTSOUND
    }

    if (!m_game->isRaven() && thingtype >= 14100 && thingtype <= 14164) {
        idenNum = thingtype - 14100; // Mus change
        thingtype = 14164; // MT_MUSICSOURCE
    }

    if (!m_game->isRaven() && thingtype == 14165 && m_game->m_mapFormat->hexen) {
        idenNum = between(0, 64, mthing.special_args[0]); // Mus change
        thingtype = 14164; // MT_MUSICSOURCE
    }

    // find which type to spawn

    // killough 8/23/98: use table for faster lookup
    type = findDoomedNum(thingtype);

    // phares 5/16/98:
    // Do not abort because of an unknown thing. Ignore it, but post a
    // warning message for the player.

    if (type == m_game->m_mobjInfo.size()) {
        // lprintf(LO_INFO, "P_SpawnMapThing: Unknown Thing type %i at (%i, %i)\n", thingtype, mthing->x, mthing->y);
        return nullptr;
    }

    // don't spawn keycards and players in deathmatch

    if (m_game->m_deathmatch && m_game->m_mobjInfo[type].m_flags & MF_NOTDMATCH) {
        return nullptr;
    }

    // don't spawn any monsters if -nomonsters

    if (m_game->m_nomonsters && (type == MT_SKULL || (m_game->m_mobjInfo[type].m_flags & MF_COUNTKILL))) {
        return nullptr;
    }

    return spawnIt();
}

void PlayManager::spawnBlood(Fixed x, Fixed y, Fixed z, int damage, Mobj* bleeder) {
    // killough 5/5/98: remove dependence on order of evaluation:
    int t = m_game->m_rng.random(pr_spawnblood);
    z += (t - m_game->m_rng.random(pr_spawnblood)) << 10;
    auto th = spawnMobj(x, y, z, MT_BLOOD);
    th->momz = FRACUNIT * 2;
    th->tics -= m_game->m_rng.random(pr_spawnblood) & 3;
    th->color = bleeder->info->m_bloodcolor;

    if (th->tics < 1) {
        th->tics = 1;
    }

    if (damage <= 12 && damage >= 9) {
        th->setState(S_BLOOD2);
    } else if (damage < 9) {
        th->setState(S_BLOOD3);
    }
}

void PlayManager::bloodSplatter(Fixed x, Fixed y, Fixed z, Mobj* originator) {
    auto mo = spawnMobj(x, y, z, m_game->m_mtBloodSplatter);
    mo->target = Mobj::ref(originator);
    mo->momx = m_game->m_rng.subRandom() << m_game->m_bloodSplatterShift;
    mo->momy = m_game->m_rng.subRandom() << m_game->m_bloodSplatterShift;
    mo->momz = FRACUNIT * m_game->m_bloodSplatterWeight;
}

void PlayManager::startButton(Linedef* linedef, ButtonWhere where, LumpTexture* sw, int time) {
    if (!m_game->isRaven()) {
        // See if button is already pressed
        for (size_t i = 0; i < MAXBUTTONS; i++) {
            if (m_buttonList[i].m_timer && m_buttonList[i].m_line == linedef)
                return;
        }
    }

    for (size_t i = 0; i < MAXBUTTONS; i++) {
        if (!m_buttonList[i].m_timer) // use first unused element of list
        {
            m_buttonList[i].m_line = linedef;
            m_buttonList[i].m_where = where;
            m_buttonList[i].m_switchIdx = sw;
            m_buttonList[i].m_timer = time;
            /* use sound origin of line itself - no need to compatibility-wrap
       * as the popout code gets it wrong whatever its value */
            m_buttonList[i].m_soundOrg = &linedef->soundorg;
            return;
        }
    }

    // I_Error("P_StartButton: no button slots left!");
    abort();
}

PlaneMoveResult
PlayManager::moveFloorPlane(Sector* sector, Fixed speed, Fixed dest, int crush, int direction, bool hexencrush) {
    bool flag;
    Fixed lastpos;
    Fixed destheight; //jff 02/04/98 used to keep floors from moving thru each other

    m_game->m_dirtyHeightSectors.insert(sector);

    auto& map = m_game->m_map;

    switch (direction) {
    case -1:
        // Moving a floor down
        if (sector->floorheight - speed < dest) {
            lastpos = sector->floorheight;
            sector->floorheight = dest;
            flag = map.checkSector(sector, crush); //jff 3/19/98 use faster chk
            if (flag == true) {
                sector->floorheight = lastpos;
                map.checkSector(sector, crush); //jff 3/19/98 use faster chk
            }
            return pastdest;
        } else {
            lastpos = sector->floorheight;
            sector->floorheight -= speed;
            flag = map.checkSector(sector, crush); //jff 3/19/98 use faster chk
            /* cph - make more compatible with original Doom, by
         *  reintroducing this code. This means floors can't lower
         *  if objects are stuck in the ceiling */
            if (flag && m_game->m_comp[comp_floors]) {
                sector->floorheight = lastpos;
                map.changeSector(sector, crush);
                return crushed;
            }
        }
        break;

    case 1:
        // Moving a floor up
        // jff 02/04/98 keep floor from moving thru ceilings
        // jff 2/22/98 weaken check to demo_compatibility
        destheight = (m_game->m_comp[comp_floors] || dest < sector->ceilingheight) ? dest : sector->ceilingheight;
        if (sector->floorheight + speed > destheight) {
            lastpos = sector->floorheight;
            sector->floorheight = destheight;
            flag = map.checkSector(sector, crush); //jff 3/19/98 use faster chk
            if (flag == true) {
                sector->floorheight = lastpos;
                map.checkSector(sector, crush); //jff 3/19/98 use faster chk
            }
            return pastdest;
        } else {
            // crushing is possible
            lastpos = sector->floorheight;
            sector->floorheight += speed;
            flag = map.checkSector(sector, crush); //jff 3/19/98 use faster chk
            if (flag == true) {
                /* jff 1/25/98 fix floor crusher */
                if (!hexencrush && m_game->m_comp[comp_floors]) {
                    //e6y: warning about potential desynch
                    // if (crush == STAIRS_UNINITIALIZED_CRUSH_FIELD_VALUE) {
                    //     lprintf(LO_WARN,
                    //             "T_MoveFloorPlane: Stairs which can potentially crush may lead to desynch in "
                    //             "compatibility mode.\n");
                    //     lprintf(LO_WARN,
                    //             " gametic: %d, sector: %d, complevel: %d\n",
                    //             gametic,
                    //             sector->iSectorID,
                    //             compatibility_level);
                    // }

                    if (crush >= 0)
                        return crushed;
                }
                sector->floorheight = lastpos;
                map.checkSector(sector, crush); //jff 3/19/98 use faster chk
                return crushed;
            }
        }
        break;
    }

    return ok;
}

PlaneMoveResult
PlayManager::moveCeilingPlane(Sector* sector, Fixed speed, Fixed dest, int crush, int direction, bool hexencrush) {
    // if (V_IsOpenGLMode()) {
    //     gld_UpdateSplitData(sector);
    // }
    m_game->m_dirtyHeightSectors.insert(sector);

    switch (direction) {
    case -1: {
        // moving a ceiling down
        // jff 02/04/98 keep ceiling from moving thru floors
        // jff 2/22/98 weaken check to demo_compatibility
        Fixed destheight = (m_game->m_comp[comp_floors] || dest > sector->floorheight) ? dest : sector->floorheight;
        if (sector->ceilingheight - speed < destheight) {
            Fixed lastpos = sector->ceilingheight;
            sector->ceilingheight = destheight;
            bool flag = m_game->m_map.checkSector(sector, crush); //jff 3/19/98 use faster chk

            if (flag == true) {
                sector->ceilingheight = lastpos;
                m_game->m_map.checkSector(sector, crush); //jff 3/19/98 use faster chk
            }
            return pastdest;
        } else {
            // crushing is possible
            Fixed lastpos = sector->ceilingheight;
            sector->ceilingheight -= speed;
            bool flag = m_game->m_map.checkSector(sector, crush); //jff 3/19/98 use faster chk

            if (flag == true) {
                if (!hexencrush && crush >= 0)
                    return crushed;
                sector->ceilingheight = lastpos;
                m_game->m_map.checkSector(sector, crush); //jff 3/19/98 use faster chk
                return crushed;
            }
        }
        break;
    }

    case 1: {
        // moving a ceiling up
        if (sector->ceilingheight + speed > dest) {
            Fixed lastpos = sector->ceilingheight;
            sector->ceilingheight = dest;
            bool flag = m_game->m_map.checkSector(sector, crush); //jff 3/19/98 use faster chk
            if (flag == true) {
                sector->ceilingheight = lastpos;
                m_game->m_map.checkSector(sector, crush); //jff 3/19/98 use faster chk
            }
            return pastdest;
        } else {
            sector->ceilingheight += speed;
            m_game->m_map.checkSector(sector, crush); //jff 3/19/98 use faster chk
        }
        break;
    }
    }

    return ok;
}

bool PlayManager::checkTag(Linedef* line) {
    /* tag not zero, allowed, or
   * killough 11/98: compatibility option */
    if (m_game->m_comp[comp_zerotags] || line->special_args[0]) //e6y
        return true;

    switch (line->special) {
    case 1: // Manual door specials
    case 26:
    case 27:
    case 28:
    case 31:
    case 32:
    case 33:
    case 34:
    case 117:
    case 118:

    case 139: // Lighting specials
    case 170:
    case 79:
    case 35:
    case 138:
    case 171:
    case 81:
    case 13:
    case 192:
    case 169:
    case 80:
    case 12:
    case 194:
    case 173:
    case 157:
    case 104:
    case 193:
    case 172:
    case 156:
    case 17:

    case 195: // Thing teleporters
    case 174:
    case 97:
    case 39:
    case 126:
    case 125:
    case 210:
    case 209:
    case 208:
    case 207:

    case 11: // Exits
    case 52:
    case 197:
    case 51:
    case 124:
    case 198:

    case 48: // Scrolling walls
    case 85:
        return true; // zero tag allowed

    default:
        break;
    }
    return false; // zero tag not allowed
}

int PlayManager::verticalDoor(Linedef* line, Mobj* thing) {
    // heretic_note: I don't see where the return value is used...keeping heretic signature
    if (m_game->isHeretic()) {
        // Heretic_EV_VerticalDoor(line, thing); TODO heretic
        return 0;
    }

    //  Check for locks
    Player* player = thing->player;

    switch (line->special) {
    case 26: // Blue Lock
    case 32:
        if (!player)
            return 0;
        if (!player->cards[it_bluecard] && !player->cards[it_blueskull]) {
            // dsda_AddPlayerMessage(s_PD_BLUEK, player); TODO message sound
            player->startSound(sfx_oof);
            return 0;
        }
        break;

    case 27: // Yellow Lock
    case 34:
        if (!player)
            return 0;
        if (!player->cards[it_yellowcard] && !player->cards[it_yellowskull]) {
            // dsda_AddPlayerMessage(s_PD_YELLOWK, player);
            player->startSound(sfx_oof);
            return 0;
        }
        break;

    case 28: // Red Lock
    case 33:
        if (!player)
            return 0;
        if (!player->cards[it_redcard] && !player->cards[it_redskull]) {
            // dsda_AddPlayerMessage(s_PD_REDK, player);
            player->startSound(sfx_oof);
            return 0;
        }
        break;

    default:
        break;
    }

    // if the wrong side of door is pushed, give oof sound
    if (line->sidenum[1] == NO_INDEX) // killough
    {
        player->startSound(sfx_oof);
        return 0;
    }

    // get the sector on the second side of activating linedef
    Sector* sec = m_game->m_map.m_sidedefs[line->sidenum[1]].sector;

    /* if door already has a thinker, use it
   * cph 2001/04/05 -
   * Ok, this is a disaster area. We're assuming that sec->ceilingdata
   *  is a vldoor_t! What if this door is controlled by both DR lines
   *  and by switches? I don't know how to fix that.
   * Secondly, original Doom didn't distinguish floor/lighting/ceiling
   *  actions, so we need to do the same in demo compatibility mode.
   */
    Thinker* door = sec->m_ceilingdata;
    auto ddoor = dyn_cast<Door>(door);
    if (m_game->hasDemoCompatibility()) {
        if (!door)
            door = sec->m_floordata;
    }
    /* If this is a repeatable line, and the door is already moving, then we can just reverse the current action. Note that in prboom 2.3.0 I erroneously removed the if-this-is-repeatable check, hence the prboom_4_compatibility clause below (foolishly assumed that already moving implies repeatable - but it could be moving due to another switch, e.g. lv19-509) */
    if (door &&
        ((m_game->m_compLevel == prboom_4_compatibility) || (line->special == 1) || (line->special == 117) ||
         (line->special == 26) || (line->special == 27) || (line->special == 28))) {
        /* For old demos we have to emulate the old buggy behavior and
     * mess up non-T_VerticalDoor actions.
     */
        if (m_game->m_compLevel < prboom_4_compatibility || ddoor) {
            /* cph - we are writing outval to door->direction iff it is non-zero */
            signed int outval = 0;

            /* An already moving repeatable door which is being re-pressed, or a
       * monster is trying to open a closing door - so change direction
       * DEMOSYNC: we only read door->direction now if it really is a door.
       */
            if (ddoor && ddoor->direction == -1) {
                outval = 1; /* go back up */
            } else if (player) {
                outval = -1; /* go back down */
            }

            /* Write this to the thinker. In demo compatibility mode, we might be
       *  overwriting a field of a non-vldoor_t thinker - we need to add any
       *  other thinker types here if any demos depend on specific fields
       *  being corrupted by this.
       */
            if (outval) {
                if (ddoor) {
                    ddoor->direction = outval;
                } else if (auto p = dyn_cast<Plat>(door)) {
                    p->wait = outval;
                } /*else {
                    lprintf(LO_DEBUG, "EV_VerticalDoor: unknown thinker.function in thinker corruption emulation");
                }*/

                return 1;
            }
        }
        /* Either we're in prboom >=v2.3 and it's not a door, or it's a door but
     * we're a monster and don't want to shut it; exit with no action.
     */
        return 0;
    }

    // emit proper sound
    switch (line->special) {
    case 117: // blazing door raise
    case 118: // blazing door open
        m_game->startSectorSound(sec, sfx_bdopn);
        break;

    default: // normal or locked door sound
        m_game->startSectorSound(sec, sfx_doropn);
        break;
    }

    // new door thinker
    auto newDoor = std::make_shared<Door>(m_game);
    addThinker(newDoor);
    sec->m_ceilingdata = newDoor.get(); //jff 2/22/98
    newDoor->sector = sec;
    newDoor->direction = 1;
    newDoor->speed = VDOORSPEED;
    newDoor->topwait = VDOORWAIT;
    newDoor->line = line; // jff 1/31/98 remember line that triggered us

    /* killough 10/98: use gradual lighting changes if nonzero tag given */
    newDoor->lighttag = m_game->m_comp[comp_doorlight] ? 0 : line->special_args[0];

    // set the type of newDoor from the activating linedef type
    switch (line->special) {
    case 1:
    case 26:
    case 27:
    case 28:
        newDoor->type = normal;
        break;

    case 31:
    case 32:
    case 33:
    case 34:
        newDoor->type = openDoor;
        line->special = 0;
        break;

    case 117: // blazing newDoor raise
        newDoor->type = blazeRaise;
        newDoor->speed = VDOORSPEED * 4;
        break;
    case 118: // blazing newDoor open
        newDoor->type = blazeOpen;
        line->special = 0;
        newDoor->speed = VDOORSPEED * 4;
        break;

    default:
        newDoor->lighttag = 0; // killough 10/98
        break;
    }

    // find the top and bottom of the movement range
    newDoor->topheight = findLowestCeilingSurrounding(sec);
    newDoor->topheight -= 4 * FRACUNIT;
    return 1;
}

int PlayManager::doDoor(Linedef* line, DoorType type) {
    int rtn = 0;

    // open all doors with the same tag as the activating line
    for (Sector* sec : m_game->m_map.getSectorsForTag(line->special_args[0])) {
        // if the ceiling already moving, don't start the door action
        if (ceilingActive(sec)) //jff 2/22/98
            continue;

        // new door thinker
        rtn = 1;
        auto door = std::make_shared<Door>(m_game);
        addThinker(door);
        sec->m_ceilingdata = door.get(); //jff 2/22/98

        door->sector = sec;
        door->type = type;
        door->topwait = VDOORWAIT;
        door->speed = VDOORSPEED;
        door->line = line; // jff 1/31/98 remember line that triggered us
        door->lighttag = 0; /* killough 10/98: no light effects with tagged doors */

        // setup door parameters according to type of door
        switch (type) {
        case blazeClose:
            door->topheight = findLowestCeilingSurrounding(sec);
            door->topheight -= 4 * FRACUNIT;
            door->direction = -1;
            door->speed = VDOORSPEED * 4;
            m_game->startSectorSound(door->sector, sfx_bdcls);
            break;

        case closeDoor:
        case vld_close:
            door->topheight = findLowestCeilingSurrounding(sec);
            door->topheight -= 4 * FRACUNIT;
            door->direction = -1;
            m_game->startSectorSound(door->sector, m_game->m_sfxDorcls);
            break;

        case close30ThenOpen:
        case vld_close30ThenOpen:
            door->topheight = sec->ceilingheight;
            door->direction = -1;
            m_game->startSectorSound(door->sector, m_game->m_sfxDorcls);
            break;

        case blazeRaise:
        case blazeOpen:
            door->direction = 1;
            door->topheight = findLowestCeilingSurrounding(sec);
            door->topheight -= 4 * FRACUNIT;
            door->speed = VDOORSPEED * 4;
            if (door->topheight != sec->ceilingheight)
                m_game->startSectorSound(door->sector, sfx_bdopn);
            break;

        case vld_normal_turbo:
            door->type = vld_normal;
            door->speed = VDOORSPEED * 3;
            // fall through

        case normal:
        case openDoor:
        case vld_normal:
        case vld_open:
            door->direction = 1;
            door->topheight = findLowestCeilingSurrounding(sec);
            door->topheight -= 4 * FRACUNIT;
            if (door->topheight != sec->ceilingheight)
                m_game->startSectorSound(door->sector, m_game->m_sfxDoropn);
            break;

        default:
            break;
        }
    }
    return rtn;
}

Fixed PlayManager::findLowestCeilingSurrounding(Sector* sec) {
    Fixed height = INT_MAX;

    /* jff 3/12/98 avoid ovf in height calculations */
    if (!m_game->m_comp[comp_model])
        height = 32000 * FRACUNIT;

    for (size_t i = 0; i < sec->m_lines.size(); i++) {
        Sector* other = getNextSector(sec->m_lines[i], sec);

        if (!other)
            continue;

        if (other->ceilingheight < height)
            height = other->ceilingheight;
    }
    return height;
}

Fixed PlayManager::findLowestFloorSurrounding(Sector* sec) {
    Fixed floor = sec->floorheight;

    for (Linedef* check : sec->m_lines) {
        Sector* other = getNextSector(check, sec);

        if (!other)
            continue;

        if (other->floorheight < floor)
            floor = other->floorheight;
    }
    return floor;
}

Fixed PlayManager::findHighestFloorSurrounding(Sector* sec) {
    Fixed floor = -500 * FRACUNIT;

    //jff 1/26/98 Fix initial value for floor to not act differently
    //in sections of wad that are below -500 units
    if (!m_game->m_comp[comp_model]) /* jff 3/12/98 avoid ovf */
        floor = -32000 * FRACUNIT; // in height calculations

    for (Linedef* check : sec->m_lines) {
        Sector* other = getNextSector(check, sec);

        if (!other)
            continue;

        if (other->floorheight > floor)
            floor = other->floorheight;
    }
    return floor;
}

Fixed PlayManager::findHighestCeilingSurrounding(Sector* sec) {
    Fixed height = 0;

    /* jff 1/26/98 Fix initial value for floor to not act differently
   * in sections of wad that are below 0 units
   * jff 3/12/98 avoid ovf in height calculations */
    if (!m_game->m_comp[comp_model])
        height = -32000 * FRACUNIT;

    for (size_t i = 0; i < sec->m_lines.size(); i++) {
        Linedef* check = sec->m_lines[i];
        Sector* other = getNextSector(check, sec);

        if (!other)
            continue;

        if (other->ceilingheight > height)
            height = other->ceilingheight;
    }
    return height;
}

Fixed PlayManager::findNextHighestFloor(Sector* sec, int currentheight) {
    Sector* other;
    int i;

    // e6y
    // Original P_FindNextHighestFloor() is restored for demo_compatibility
    // Adapted for prboom's complevels
    if (m_game
            ->hasDemoCompatibility() /* && !m_game->m_prboomComp[PC_FORCE_BOOM_FINDNEXTHIGHESTFLOOR].state TODO m_game->m_prboomComp */) {
        int h;
        int min;
        static int MAX_ADJOINING_SECTORS = 0;
        static std::vector<Fixed> heightlist;
        Linedef* check;
        Fixed height = currentheight;
        static Fixed last_height_0 = 0;

        // 20 adjoining sectors max!
        if (!MAX_ADJOINING_SECTORS)
            MAX_ADJOINING_SECTORS = 20;
        // MAX_ADJOINING_SECTORS = dsda_Flag(dsda_arg_doom95) ? 500 : 20; TODO dsda_Flag

        if (sec->m_lines.size() > heightlist.size()) {
            size_t finalSize = heightlist.size();
            do {
                finalSize = finalSize ? finalSize * 2 : 128;
            } while (sec->m_lines.size() > finalSize);
            heightlist.resize(finalSize);
        }

        for (i = 0, h = 0; i < sec->m_lines.size(); i++) {
            check = sec->m_lines[i];
            other = getNextSector(check, sec);

            if (!other)
                continue;

            if (other->floorheight > height) {
                // e6y
                // Emulation of stack overflow.
                // 20: overflow affects nothing - just a luck;
                // 21: can be emulated;
                // 22..26: overflow affects saved registers - unpredictable behaviour, can crash;
                // 27: overflow affects return address - crash with high probability;
                if (m_game->m_compLevel < dosdoom_compatibility && h >= MAX_ADJOINING_SECTORS) {
                    if (h == MAX_ADJOINING_SECTORS + 1)
                        height = other->floorheight;

                    // 20 & 21 are common and not "warning" worthy
                    // if (h > MAX_ADJOINING_SECTORS + 1) {
                    //     lprintf(LO_WARN,
                    //             "P_FindNextHighestFloor: Overflow of heightlist[%d] array is detected.\n",
                    //             MAX_ADJOINING_SECTORS);
                    //     lprintf(LO_WARN,
                    //             " Sector %d, line %d, heightlist index %d: ",
                    //             sec->iSectorID,
                    //             sec->lines[i]->iLineID,
                    //             h);

                    //     if (h <= MAX_ADJOINING_SECTORS + 6)
                    //         lprintf(LO_WARN, "cannot be emulated - unpredictable behaviour.\n");
                    //     else
                    //         lprintf(LO_WARN, "cannot be emulated - crash with high probability.\n");
                    // }
                }
                heightlist[h++] = other->floorheight;
            }

            // Check for overflow. Warning.
            if (m_game->m_compLevel >= dosdoom_compatibility && h >= MAX_ADJOINING_SECTORS) {
                // lprintf(LO_WARN, "Sector with more than 20 adjoining sectors\n");
                break;
            }
        }

        // Find lowest height in list
        if (!h) {
            // cph - my guess at doom v1.2 - 1.4beta compatibility here.
            // If there are no higher neighbouring sectors, Heretic just returned
            // heightlist[0] (local variable), i.e. noise off the stack. 0 is right for
            // RETURN01 E1M2, so let's take that.
            //
            // SmileTheory's response:
            // It's not *quite* random stack noise. If this function is called
            // as part of a loop, heightlist will be at the same location as in
            // the previous call. Doing it this way fixes 1_ON_1.WAD.
            return (m_game->m_compLevel < doom_1666_compatibility ? last_height_0 : Fixed(currentheight));
        }

        last_height_0 = heightlist[0];
        min = heightlist[0];

        // Range checking?
        for (i = 1; i < h; i++) {
            if (heightlist[i] < min)
                min = heightlist[i];
        }

        return min;
    }

    for (i = 0; i < sec->m_lines.size(); i++)
        if ((other = getNextSector(sec->m_lines[i], sec)) && other->floorheight > currentheight) {
            int height = other->floorheight;
            while (++i < sec->m_lines.size())
                if ((other = getNextSector(sec->m_lines[i], sec)) && other->floorheight < height &&
                    other->floorheight > currentheight)
                    height = other->floorheight;
            return height;
        }
    /* cph - my guess at doom v1.2 - 1.4beta compatibility here.
   * If there are no higher neighbouring sectors, Heretic just returned
   * heightlist[0] (local variable), i.e. noise off the stack. 0 is right for
   * RETURN01 E1M2, so let's take that. */
    return (m_game->m_compLevel < doom_1666_compatibility ? 0 : currentheight);
}

Fixed PlayManager::findNextLowestFloor(Sector* sec, int currentheight) {
    for (size_t i = 0; i < sec->m_lines.size(); i++) {
        Sector* other;
        if ((other = getNextSector(sec->m_lines[i], sec)) && other->floorheight < currentheight) {
            int height = other->floorheight;
            while (++i < sec->m_lines.size())
                if ((other = getNextSector(sec->m_lines[i], sec)) && other->floorheight > height &&
                    other->floorheight < currentheight)
                    height = other->floorheight;
            return height;
        }
    }
    return currentheight;
}

Fixed PlayManager::findNextHighestCeiling(Sector* sec, int currentheight) {
    for (size_t i = 0; i < sec->m_lines.size(); i++) {
        Sector* other;
        if ((other = getNextSector(sec->m_lines[i], sec)) && other->ceilingheight > currentheight) {
            int height = other->ceilingheight;
            while (++i < sec->m_lines.size())
                if ((other = getNextSector(sec->m_lines[i], sec)) && other->ceilingheight < height &&
                    other->ceilingheight > currentheight)
                    height = other->ceilingheight;
            return height;
        }
    }
    return currentheight;
}

Fixed PlayManager::findNextLowestCeiling(Sector* sec, int currentheight) {
    for (size_t i = 0; i < sec->m_lines.size(); i++) {
        Sector* other;
        if ((other = getNextSector(sec->m_lines[i], sec)) && other->ceilingheight < currentheight) {
            int height = other->ceilingheight;
            while (++i < sec->m_lines.size())
                if ((other = getNextSector(sec->m_lines[i], sec)) && other->ceilingheight > height &&
                    other->ceilingheight < currentheight)
                    height = other->ceilingheight;
            return height;
        }
    }
    return currentheight;
}

Fixed PlayManager::findShortestTextureAround(Sector* sec) {
    int minsize = INT_MAX;
    int i;

    if (!m_game->m_comp[comp_model])
        minsize = 32000 << FRACBITS; //jff 3/13/98 prevent overflow in height calcs

    for (Linedef* line : sec->m_lines) {
        if (isTwoSided(line)) {
            Sidedef* side = getSide(line, 0);
            // TODO
            // if (side->bottomtexture > 0) //jff 8/14/98 texture 0 is a placeholder
            if (side->bottomtexture.m_texture->getHeight() < minsize)
                minsize = side->bottomtexture.m_texture->getHeight();
            side = getSide(line, 1);
            // if (side->bottomtexture > 0) //jff 8/14/98 texture 0 is a placeholder
            if (side->bottomtexture.m_texture->getHeight() < minsize)
                minsize = side->bottomtexture.m_texture->getHeight();
        }
    }
    return minsize;
}

Fixed PlayManager::findShortestUpperAround(Sector* sec) {
    int minsize = INT_MAX;
    if (!m_game->m_comp[comp_model])
        minsize = 32000 << FRACBITS; //jff 3/13/98 prevent overflow
    // in height calcs
    for (Linedef* line : sec->m_lines) {
        if (isTwoSided(line)) {
            Sidedef* side = getSide(line, 0);
            // TODO
            // if (side->toptexture > 0) //jff 8/14/98 texture 0 is a placeholder
            if (side->toptexture.m_texture->getHeight() < minsize)
                minsize = side->toptexture.m_texture->getHeight();
            side = getSide(line, 1);
            // if (side->toptexture > 0) //jff 8/14/98 texture 0 is a placeholder
            if (side->toptexture.m_texture->getHeight() < minsize)
                minsize = side->toptexture.m_texture->getHeight();
        }
    }
    return minsize;
}

Sector* PlayManager::getNextSector(Linedef* line, Sector* sec) {
    //jff 1/26/98 check unneeded since line->backsector already
    //returns NULL if the line is not two sided, and does so from
    //the actual two-sidedness of the line, rather than its 2S flag

    if (m_game->m_comp[comp_model]) {
        if (!(line->flags & ML_TWOSIDED))
            return NULL;
    }

    if (line->frontsector == sec) {
        if (m_game->m_comp[comp_model] || line->backsector != sec)
            return line->backsector; //jff 5/3/98 don't retn sec unless compatibility
        else // fixes an intra-sector line breaking functions
            return nullptr; // like floor->highest floor
    }
    return line->frontsector;
}

Sector* PlayManager::findModelFloorSector(Fixed floordestheight, Sector* sec) {
    //jff 5/23/98 don't disturb sec->linecount while searching
    // but allow early exit in old demos
    int linecount = sec->m_lines.size();
    for (size_t i = 0;
         i < (m_game->hasDemoCompatibility() && sec->m_lines.size() < linecount ? sec->m_lines.size() : linecount);
         i++) {
        Linedef* line = sec->m_lines[i];
        if (isTwoSided(line)) {
            if (getSide(line, 0)->sector->m_sectorIndex == sec->m_sectorIndex)
                sec = getSide(line, 1)->sector;
            else
                sec = getSide(line, 0)->sector;

            if (m_game->isHeretic() || sec->floorheight == floordestheight)
                return sec;
        }
    }
    return nullptr;
}

Sector* PlayManager::findModelCeilingSector(Fixed ceildeshheight, Sector* sec) {
    //jff 5/23/98 don't disturb sec->linecount while searching
    // but allow early exit in old demos
    int linecount = sec->m_lines.size();
    for (size_t i = 0;
         i < (m_game->hasDemoCompatibility() && sec->m_lines.size() < linecount ? sec->m_lines.size() : linecount);
         i++) {
        Linedef* line = sec->m_lines[i];
        if (isTwoSided(line)) {
            if (getSide(line, 0)->sector->m_sectorIndex == sec->m_sectorIndex)
                sec = getSide(line, 1)->sector;
            else
                sec = getSide(line, 0)->sector;

            if (sec->ceilingheight == ceildeshheight)
                return sec;
        }
    }
    return nullptr;
}

std::vector<Sector*> PlayManager::findGenLinSectors(TriggerKind trig, Linedef* line) {
    if (trig == PushOnce || trig == PushMany) {
        Sector* sec = line->backsector;
        if (!sec)
            return {};

        return {sec};
    }

    return m_game->m_map.getSectorsForTag(line->special_args[0]);
}

void PlayManager::changeSwitchTexture(Linedef* line, int useAgain) {
    /* Rearranged a bit to avoid too much code duplication */
    LumpTexture *texture, *ttop, *tmid, *tbot;
    Sidedef& side = m_game->m_map.m_sidedefs[line->sidenum[0]];

    ttop = &side.toptexture;
    tmid = &side.midtexture;
    tbot = &side.bottomtexture;

    /* don't zero line->special until after exit switch test */
    if (!m_game->isHexen() && !useAgain)
        line->special = 0;

    /* search for a texture to change */
    texture = nullptr;
    ButtonWhere position = top;
    size_t i = 0;
    for (; i < m_game->m_switchList.size(); i++) { /* this could be more efficient... */
        if (m_game->m_switchList[i].m_texture == ttop->m_texture) {
            texture = ttop;
            position = top;
            break;
        } else if (m_game->m_switchList[i].m_texture == tmid->m_texture) {
            texture = tmid;
            position = middle;
            break;
        } else if (m_game->m_switchList[i].m_texture == tbot->m_texture) {
            texture = tbot;
            position = bottom;
            break;
        }
    }
    if (texture == nullptr)
        return; /* no switch texture was found to change */
    *texture = m_game->m_switchList[i ^ 1];

    m_game->m_dirtySidedefs.insert(&side);

    DegenMobj* soundorg = nullptr;

    int sound = 0;

    auto& alphSwitchList = WadManager::get()->getSwitchList();
    if (m_game->isHexen()) {
        // hexen has sound id in episode field
        sound = alphSwitchList[i / 2].m_episode;
        soundorg = &line->frontsector->soundorg;
    } else {
        sound = m_game->m_sfxSwtchn;
        /* use the sound origin of the linedef (its midpoint)
     * unless in a compatibility mode */
        soundorg = &line->soundorg;
        if (m_game->m_comp[comp_sound] || m_game->m_compLevel < prboom_6_compatibility) {
            /* usually NULL, unless there is another button already pressed in,
       * in which case it's the sound origin of that button press... */
            soundorg = m_buttonList[0].m_soundOrg;
        }
    }

    m_game->startLineSound(line, soundorg, sound);

    if (useAgain)
        startButton(line, position, &m_game->m_switchList[i], BUTTONTIME);
}

bool PlayManager::useSpecialLine(Mobj* thing, Linedef* line, int side, bool bossaction) {
    // dsda_WatchLineActivation(line, thing);

    // if (m_game->m_mapFormat->hexen) { TODO hexen
    //     if (side) {
    //         if (line->activation & SPAC_USEBACK) {
    //             return P_ActivateLine(line, thing, side, SPAC_USEBACK);
    //         }

    //         return false;
    //     }

    //     return P_ActivateLine(line, thing, side, SPAC_USE);
    // }

    // e6y
    // b.m. side test was broken in boom201
    if ((m_game->m_demoPlayback ? (m_game->m_demoVer != 201) : (m_game->m_compLevel != boom_201_compatibility)))
        if (side) //jff 6/1/98 fix inadvertent deletion of side test
            return false;

    // if (m_game->isHeretic())
    //     return Heretic_P_UseSpecialLine(thing, line, side, bossaction); TODO heretic

    Player* thingPlayer = thing->player;

    //jff 02/04/98 add check here for generalized floor/ceil mover
    if (!m_game->hasDemoCompatibility()) {
        // pointer to line function is NULL by default, set non-null if
        // line special is push or switch generalized linedef type
        std::function<int(Linedef*)> linefunc = nullptr;

        // check each range of generalized linedefs
        if ((unsigned)line->special >= GenEnd) {
            // Out of range for GenFloors
        } else if ((unsigned)line->special >= GenFloorBase) {
            if (!thingPlayer && !bossaction)
                if ((line->special & FloorChange) || !(line->special & FloorModel))
                    return false; // FloorModel is "Allow Monsters" if FloorChange is 0
            if (!line->special_args[0] && ((line->special & 6) != 6)) //jff 2/27/98 all non-manual
                return false; // generalized types require tag
            linefunc = [&](Linedef* line) { return doGenFloor(line); };
        } else if ((unsigned)line->special >= GenCeilingBase) {
            if (!thingPlayer && !bossaction)
                if ((line->special & CeilingChange) || !(line->special & CeilingModel))
                    return false; // CeilingModel is "Allow Monsters" if CeilingChange is 0
            if (!line->special_args[0] && ((line->special & 6) != 6)) //jff 2/27/98 all non-manual
                return false; // generalized types require tag
            linefunc = [&](Linedef* line) { return doGenCeiling(line); };
        } else if ((unsigned)line->special >= GenDoorBase) {
            if (!thingPlayer && !bossaction) {
                if (!(line->special & DoorMonster))
                    return false; // monsters disallowed from this door
                if (line->flags & ML_SECRET) // they can't open secret doors either
                    return false;
            }
            if (!line->special_args[0] && ((line->special & 6) != 6)) //jff 3/2/98 all non-manual
                return false; // generalized types require tag
            linefunc = [&](Linedef* line) { return doGenDoor(line); };
        } else if ((unsigned)line->special >= GenLockedBase) {
            if (!thingPlayer || bossaction)
                return false; // monsters disallowed from unlocking doors
            if (!canUnlockGenDoor(line, thingPlayer))
                return false;
            if (!line->special_args[0] && ((line->special & 6) != 6)) //jff 2/27/98 all non-manual
                return false; // generalized types require tag

            linefunc = [&](Linedef* line) { return doGenLockedDoor(line); };
        } else if ((unsigned)line->special >= GenLiftBase) {
            if (!thingPlayer && !bossaction)
                if (!(line->special & LiftMonster))
                    return false; // monsters disallowed
            if (!line->special_args[0] && ((line->special & 6) != 6)) //jff 2/27/98 all non-manual
                return false; // generalized types require tag
            linefunc = [&](Linedef* line) { return doGenLift(line); };
        } else if ((unsigned)line->special >= GenStairsBase) {
            if (!thingPlayer && !bossaction)
                if (!(line->special & StairMonster))
                    return false; // monsters disallowed
            if (!line->special_args[0] && ((line->special & 6) != 6)) //jff 2/27/98 all non-manual
                return false; // generalized types require tag
            linefunc = [&](Linedef* line) { return doGenStairs(line); };
        } else if ((unsigned)line->special >= GenCrusherBase) {
            if (!thingPlayer && !bossaction)
                if (!(line->special & CrusherMonster))
                    return false; // monsters disallowed
            if (!line->special_args[0] && ((line->special & 6) != 6)) //jff 2/27/98 all non-manual
                return false; // generalized types require tag
            linefunc = [&](Linedef* line) { return doGenCrusher(line); };
        }

        if (linefunc)
            switch ((line->special & TriggerType) >> TriggerTypeShift) {
            case PushOnce:
                if (!side)
                    if (linefunc(line))
                        line->special = 0;
                return true;
            case PushMany:
                if (!side)
                    linefunc(line);
                return true;
            case SwitchOnce:
                if (linefunc(line))
                    changeSwitchTexture(line, 0);
                return true;
            case SwitchMany:
                if (linefunc(line))
                    changeSwitchTexture(line, 1);
                return true;
            default: // if not a switch/push type, do nothing here
                return false;
            }
    }

    // Switches that other things can activate.
    if (!thingPlayer && !bossaction) {
        // never open secret doors
        if (line->flags & ML_SECRET)
            return false;

        switch (line->special) {
        case 1: // MANUAL DOOR RAISE
        case 32: // MANUAL BLUE
        case 33: // MANUAL RED
        case 34: // MANUAL YELLOW
        //jff 3/5/98 add ability to use teleporters for monsters
        case 195: // switch teleporters
        case 174:
        case 210: // silent switch teleporters
        case 209:
            break;

        default:
            return false;
            break;
        }
    }

    if (bossaction) {
        switch (line->special) {
        // 0-tag specials, locked switches and teleporters need to be blocked for boss actions.
        case 1: // MANUAL DOOR RAISE
        case 32: // MANUAL BLUE
        case 33: // MANUAL RED
        case 34: // MANUAL YELLOW
        case 117: // Blazing door raise
        case 118: // Blazing door open
        case 133: // BlzOpenDoor BLUE
        case 135: // BlzOpenDoor RED
        case 137: // BlzOpenDoor YEL

        case 99: // BlzOpenDoor BLUE
        case 134: // BlzOpenDoor RED
        case 136: // BlzOpenDoor YELLOW

        //jff 3/5/98 add ability to use teleporters for monsters
        case 195: // switch teleporters
        case 174:
        case 210: // silent switch teleporters
        case 209:
            return false;
            break;
        }
    }

    if (!checkTag(line)) //jff 2/27/98 disallow zero tag on some types
        return false;

    // Dispatch to handler according to linedef type
    switch (line->special) {
    // Manual doors, push type with no tag
    case 1: // Vertical Door
    case 26: // Blue Door/Locked
    case 27: // Yellow Door /Locked
    case 28: // Red Door /Locked

    case 31: // Manual door open
    case 32: // Blue locked door open
    case 33: // Red locked door open
    case 34: // Yellow locked door open

    case 117: // Blazing door raise
    case 118: // Blazing door open
        verticalDoor(line, thing);
        return true;

    // Switches (non-retriggerable)
    case 7:
        // Build Stairs
        if (buildStairs(line, build8))
            changeSwitchTexture(line, 0);
        return true;

    case 9:
        // Change Donut
        if (doDonut(line))
            changeSwitchTexture(line, 0);
        return true;

    case 11:
        /* Exit level
       * killough 10/98: prevent zombies from exiting levels
       */
        if (!bossaction && thingPlayer && thingPlayer->health <= 0 && !m_game->m_comp[comp_zombie]) {
            thing->startSound(sfx_noway);
            return false;
        }

        changeSwitchTexture(line, 0);
        // G_ExitLevel(0);
        return true;

    case 14:
        // Raise Floor 32 and change texture
        if (doPlat(line, raiseAndChange, 32))
            changeSwitchTexture(line, 0);
        return true;

    case 15:
        // Raise Floor 24 and change texture
        if (doPlat(line, raiseAndChange, 24))
            changeSwitchTexture(line, 0);
        return true;

    case 18:
        // Raise Floor to next highest floor
        if (doFloor(line, raiseFloorToNearest))
            changeSwitchTexture(line, 0);
        return true;

    case 20:
        // Raise Plat next highest floor and change texture
        if (doPlat(line, raiseToNearestAndChange, 0))
            changeSwitchTexture(line, 0);
        return true;

    case 21:
        // PlatDownWaitUpStay
        if (doPlat(line, downWaitUpStay, 0))
            changeSwitchTexture(line, 0);
        return true;

    case 23:
        // Lower Floor to Lowest
        if (doFloor(line, lowerFloorToLowest))
            changeSwitchTexture(line, 0);
        return true;

    case 29:
        // Raise Door
        if (doDoor(line, normal))
            changeSwitchTexture(line, 0);
        return true;

    case 41:
        // Lower Ceiling to Floor
        if (doCeiling(line, lowerToFloor))
            changeSwitchTexture(line, 0);
        return true;

    case 71:
        // Turbo Lower Floor
        if (doFloor(line, turboLower))
            changeSwitchTexture(line, 0);
        return true;

    case 49:
        // Ceiling Crush And Raise
        if (doCeiling(line, crushAndRaise))
            changeSwitchTexture(line, 0);
        return true;

    case 50:
        // Close Door
        if (doDoor(line, closeDoor))
            changeSwitchTexture(line, 0);
        return true;

    case 51:
        /* Secret EXIT
       * killough 10/98: prevent zombies from exiting levels
       */
        if (!bossaction && thingPlayer && thingPlayer->health <= 0 && !m_game->m_comp[comp_zombie]) {
            thing->startSound(sfx_noway);
            return false;
        }

        changeSwitchTexture(line, 0);
        // G_SecretExitLevel(0);
        return true;

    case 55:
        // Raise Floor Crush
        if (doFloor(line, raiseFloorCrush))
            changeSwitchTexture(line, 0);
        return true;

    case 101:
        // Raise Floor
        if (doFloor(line, raiseFloor))
            changeSwitchTexture(line, 0);
        return true;

    case 102:
        // Lower Floor to Surrounding floor height
        if (doFloor(line, lowerFloor))
            changeSwitchTexture(line, 0);
        return true;

    case 103:
        // Open Door
        if (doDoor(line, openDoor))
            changeSwitchTexture(line, 0);
        return true;

    case 111:
        // Blazing Door Raise (faster than TURBO!)
        if (doDoor(line, blazeRaise))
            changeSwitchTexture(line, 0);
        return true;

    case 112:
        // Blazing Door Open (faster than TURBO!)
        if (doDoor(line, blazeOpen))
            changeSwitchTexture(line, 0);
        return true;

    case 113:
        // Blazing Door Close (faster than TURBO!)
        if (doDoor(line, blazeClose))
            changeSwitchTexture(line, 0);
        return true;

    case 122:
        // Blazing PlatDownWaitUpStay
        if (doPlat(line, blazeDWUS, 0))
            changeSwitchTexture(line, 0);
        return true;

    case 127:
        // Build Stairs Turbo 16
        if (buildStairs(line, turbo16))
            changeSwitchTexture(line, 0);
        return true;

    case 131:
        // Raise Floor Turbo
        if (doFloor(line, raiseFloorTurbo))
            changeSwitchTexture(line, 0);
        return true;

    case 133:
        // BlzOpenDoor BLUE
    case 135:
        // BlzOpenDoor RED
    case 137:
        // BlzOpenDoor YELLOW
        if (doLockedDoor(line, blazeOpen, thing))
            changeSwitchTexture(line, 0);
        return true;

    case 140:
        // Raise Floor 512
        if (doFloor(line, raiseFloor512))
            changeSwitchTexture(line, 0);
        return true;

        // killough 1/31/98: factored out compatibility check;
        // added inner switch, relaxed check to demo_compatibility

    default:
        if (!m_game->hasDemoCompatibility())
            switch (line->special) {
                //jff 1/29/98 added linedef types to fill all functions out so that
                // all possess SR, S1, WR, W1 types

            case 158:
                // Raise Floor to shortest lower texture
                // 158 S1  DoFloor(raiseToTexture), CSW(0)
                if (doFloor(line, raiseToTexture))
                    changeSwitchTexture(line, 0);
                return true;

            case 159:
                // Raise Floor to shortest lower texture
                // 159 S1  DoFloor(lowerAndChange)
                if (doFloor(line, lowerAndChange))
                    changeSwitchTexture(line, 0);
                return true;

            case 160:
                // Raise Floor 24 and change
                // 160 S1  DoFloor(raiseFloor24AndChange)
                if (doFloor(line, raiseFloor24AndChange))
                    changeSwitchTexture(line, 0);
                return true;

            case 161:
                // Raise Floor 24
                // 161 S1  DoFloor(raiseFloor24)
                if (doFloor(line, raiseFloor24))
                    changeSwitchTexture(line, 0);
                return true;

            case 162:
                // Moving floor min n to max n
                // 162 S1  DoPlat(perpetualRaise,0)
                if (doPlat(line, perpetualRaise, 0))
                    changeSwitchTexture(line, 0);
                return true;

            case 163:
                // Stop Moving floor
                // 163 S1  DoPlat(perpetualRaise,0)
                stopPlat(line);
                changeSwitchTexture(line, 0);
                return true;

            case 164:
                // Start fast crusher
                // 164 S1  DoCeiling(fastCrushAndRaise)
                if (doCeiling(line, fastCrushAndRaise))
                    changeSwitchTexture(line, 0);
                return true;

            case 165:
                // Start slow silent crusher
                // 165 S1  DoCeiling(silentCrushAndRaise)
                if (doCeiling(line, silentCrushAndRaise))
                    changeSwitchTexture(line, 0);
                return true;

            case 166:
                // Raise ceiling, Lower floor
                // 166 S1 DoCeiling(raiseToHighest), DoFloor(lowerFloortoLowest)
                if (doCeiling(line, raiseToHighest) || doFloor(line, lowerFloorToLowest))
                    changeSwitchTexture(line, 0);
                return true;

            case 167:
                // Lower floor and Crush
                // 167 S1 DoCeiling(lowerAndCrush)
                if (doCeiling(line, lowerAndCrush))
                    changeSwitchTexture(line, 0);
                return true;

            case 168:
                // Stop crusher
                // 168 S1 CeilingCrushStop()
                if (ceilingCrushStop(line))
                    changeSwitchTexture(line, 0);
                return true;

            case 169:
                // Lights to brightest neighbor sector
                // 169 S1  EV_LightTurnOn(0)
                lightTurnOn(line, 0);
                changeSwitchTexture(line, 0);
                return true;

            case 170:
                // Lights to near dark
                // 170 S1  EV_LightTurnOn(35)
                lightTurnOn(line, 35);
                changeSwitchTexture(line, 0);
                return true;

            case 171:
                // Lights on full
                // 171 S1  EV_LightTurnOn(255)
                lightTurnOn(line, 255);
                changeSwitchTexture(line, 0);
                return true;

            case 172:
                // Start Lights Strobing
                // 172 S1  EV_StartLightStrobing()
                startLightStrobing(line);
                changeSwitchTexture(line, 0);
                return true;

            case 173:
                // Lights to Dimmest Near
                // 173 S1  EV_TurnTagLightsOff()
                turnTagLightsOff(line);
                changeSwitchTexture(line, 0);
                return true;

            case 174:
                // Teleport
                // 174 S1  Teleport(side,thing)
                if (m_game->m_mapFormat->evTeleport(0, line->special_args[0], line, side, thing, TELF_VANILLA))
                    changeSwitchTexture(line, 0);
                return true;

            case 175:
                // Close Door, Open in 30 secs
                // 175 S1  DoDoor(close30ThenOpen)
                if (doDoor(line, close30ThenOpen))
                    changeSwitchTexture(line, 0);
                return true;

            case 189: //jff 3/15/98 create texture change no motion type
                // Texture Change Only (Trigger)
                // 189 S1 Change Texture/Type Only
                if (doChange(line, trigChangeOnly, line->special_args[0]))
                    changeSwitchTexture(line, 0);
                return true;

            case 203:
                // Lower ceiling to lowest surrounding ceiling
                // 203 S1 DoCeiling(lowerToLowest)
                if (doCeiling(line, lowerToLowest))
                    changeSwitchTexture(line, 0);
                return true;

            case 204:
                // Lower ceiling to highest surrounding floor
                // 204 S1 DoCeiling(lowerToMaxFloor)
                if (doCeiling(line, lowerToMaxFloor))
                    changeSwitchTexture(line, 0);
                return true;

            case 209:
                // killough 1/31/98: silent teleporter
                //jff 209 S1 SilentTeleport
                if (m_game->m_mapFormat->evTeleport(0, line->special_args[0], line, side, thing, TELF_SILENT))
                    changeSwitchTexture(line, 0);
                return true;

            case 241: //jff 3/15/98 create texture change no motion type
                // Texture Change Only (Numeric)
                // 241 S1 Change Texture/Type Only
                if (doChange(line, numChangeOnly, line->special_args[0]))
                    changeSwitchTexture(line, 0);
                return true;

            case 221:
                // Lower floor to next lowest floor
                // 221 S1 Lower Floor To Nearest Floor
                if (doFloor(line, lowerFloorToNearest))
                    changeSwitchTexture(line, 0);
                return true;

            case 229:
                // Raise elevator next floor
                // 229 S1 Raise Elevator next floor
                if (doElevator(line, elevateUp))
                    changeSwitchTexture(line, 0);
                return true;

            case 233:
                // Lower elevator next floor
                // 233 S1 Lower Elevator next floor
                if (doElevator(line, elevateDown))
                    changeSwitchTexture(line, 0);
                return true;

            case 237:
                // Elevator to current floor
                // 237 S1 Elevator to current floor
                if (doElevator(line, elevateCurrent))
                    changeSwitchTexture(line, 0);
                return true;

                // jff 1/29/98 end of added S1 linedef types

                //jff 1/29/98 added linedef types to fill all functions out so that
                // all possess SR, S1, WR, W1 types

            case 78: //jff 3/15/98 create texture change no motion type
                // Texture Change Only (Numeric)
                // 78 SR Change Texture/Type Only
                if (doChange(line, numChangeOnly, line->special_args[0]))
                    changeSwitchTexture(line, 1);
                return true;

            case 176:
                // Raise Floor to shortest lower texture
                // 176 SR  DoFloor(raiseToTexture), CSW(1)
                if (doFloor(line, raiseToTexture))
                    changeSwitchTexture(line, 1);
                return true;

            case 177:
                // Raise Floor to shortest lower texture
                // 177 SR  DoFloor(lowerAndChange)
                if (doFloor(line, lowerAndChange))
                    changeSwitchTexture(line, 1);
                return true;

            case 178:
                // Raise Floor 512
                // 178 SR  DoFloor(raiseFloor512)
                if (doFloor(line, raiseFloor512))
                    changeSwitchTexture(line, 1);
                return true;

            case 179:
                // Raise Floor 24 and change
                // 179 SR  DoFloor(raiseFloor24AndChange)
                if (doFloor(line, raiseFloor24AndChange))
                    changeSwitchTexture(line, 1);
                return true;

            case 180:
                // Raise Floor 24
                // 180 SR  DoFloor(raiseFloor24)
                if (doFloor(line, raiseFloor24))
                    changeSwitchTexture(line, 1);
                return true;

            case 181:
                // Moving floor min n to max n
                // 181 SR  DoPlat(perpetualRaise,0)

                doPlat(line, perpetualRaise, 0);
                changeSwitchTexture(line, 1);
                return true;

            case 182:
                // Stop Moving floor
                // 182 SR  DoPlat(perpetualRaise,0)
                stopPlat(line);
                changeSwitchTexture(line, 1);
                return true;

            case 183:
                // Start fast crusher
                // 183 SR  DoCeiling(fastCrushAndRaise)
                if (doCeiling(line, fastCrushAndRaise))
                    changeSwitchTexture(line, 1);
                return true;

            case 184:
                // Start slow crusher
                // 184 SR  DoCeiling(crushAndRaise)
                if (doCeiling(line, crushAndRaise))
                    changeSwitchTexture(line, 1);
                return true;

            case 185:
                // Start slow silent crusher
                // 185 SR  DoCeiling(silentCrushAndRaise)
                if (doCeiling(line, silentCrushAndRaise))
                    changeSwitchTexture(line, 1);
                return true;

            case 186:
                // Raise ceiling, Lower floor
                // 186 SR DoCeiling(raiseToHighest), DoFloor(lowerFloortoLowest)
                if (doCeiling(line, raiseToHighest) || doFloor(line, lowerFloorToLowest))
                    changeSwitchTexture(line, 1);
                return true;

            case 187:
                // Lower floor and Crush
                // 187 SR DoCeiling(lowerAndCrush)
                if (doCeiling(line, lowerAndCrush))
                    changeSwitchTexture(line, 1);
                return true;

            case 188:
                // Stop crusher
                // 188 SR CeilingCrushStop()
                if (ceilingCrushStop(line))
                    changeSwitchTexture(line, 1);
                return true;

            case 190: //jff 3/15/98 create texture change no motion type
                // Texture Change Only (Trigger)
                // 190 SR Change Texture/Type Only
                if (doChange(line, trigChangeOnly, line->special_args[0]))
                    changeSwitchTexture(line, 1);
                return true;

            case 191:
                // Lower Pillar, Raise Donut
                // 191 SR  DoDonut()
                if (doDonut(line))
                    changeSwitchTexture(line, 1);
                return true;

            case 192:
                // Lights to brightest neighbor sector
                // 192 SR  EV_LightTurnOn(0)
                lightTurnOn(line, 0);
                changeSwitchTexture(line, 1);
                return true;

            case 193:
                // Start Lights Strobing
                // 193 SR  EV_StartLightStrobing()
                startLightStrobing(line);
                changeSwitchTexture(line, 1);
                return true;

            case 194:
                // Lights to Dimmest Near
                // 194 SR  EV_TurnTagLightsOff()
                turnTagLightsOff(line);
                changeSwitchTexture(line, 1);
                return true;

            case 195:
                // Teleport
                // 195 SR  Teleport(side,thing)
                if (m_game->m_mapFormat->evTeleport(0, line->special_args[0], line, side, thing, TELF_VANILLA))
                    changeSwitchTexture(line, 1);
                return true;

            case 196:
                // Close Door, Open in 30 secs
                // 196 SR  DoDoor(close30ThenOpen)
                if (doDoor(line, close30ThenOpen))
                    changeSwitchTexture(line, 1);
                return true;

            case 205:
                // Lower ceiling to lowest surrounding ceiling
                // 205 SR DoCeiling(lowerToLowest)
                if (doCeiling(line, lowerToLowest))
                    changeSwitchTexture(line, 1);
                return true;

            case 206:
                // Lower ceiling to highest surrounding floor
                // 206 SR DoCeiling(lowerToMaxFloor)
                if (doCeiling(line, lowerToMaxFloor))
                    changeSwitchTexture(line, 1);
                return true;

            case 210:
                // killough 1/31/98: silent teleporter
                //jff 210 SR SilentTeleport
                if (m_game->m_mapFormat->evTeleport(0, line->special_args[0], line, side, thing, TELF_SILENT))
                    changeSwitchTexture(line, 1);
                return true;

            case 211: //jff 3/14/98 create instant toggle floor type
                // Toggle Floor Between C and F Instantly
                // 211 SR Toggle Floor Instant
                if (doPlat(line, toggleUpDn, 0))
                    changeSwitchTexture(line, 1);
                return true;

            case 222:
                // Lower floor to next lowest floor
                // 222 SR Lower Floor To Nearest Floor
                if (doFloor(line, lowerFloorToNearest))
                    changeSwitchTexture(line, 1);
                return true;

            case 230:
                // Raise elevator next floor
                // 230 SR Raise Elevator next floor
                if (doElevator(line, elevateUp))
                    changeSwitchTexture(line, 1);
                return true;

            case 234:
                // Lower elevator next floor
                // 234 SR Lower Elevator next floor
                if (doElevator(line, elevateDown))
                    changeSwitchTexture(line, 1);
                return true;

            case 238:
                // Elevator to current floor
                // 238 SR Elevator to current floor
                if (doElevator(line, elevateCurrent))
                    changeSwitchTexture(line, 1);
                return true;

            case 258:
                // Build stairs, step 8
                // 258 SR BuildStairs(build8)
                if (buildStairs(line, build8))
                    changeSwitchTexture(line, 1);
                return true;

            case 259:
                // Build stairs, step 16
                // 259 SR BuildStairs(turbo16)
                if (buildStairs(line, turbo16))
                    changeSwitchTexture(line, 1);
                return true;

                // 1/29/98 jff end of added SR linedef types
            }
        break;

    // Buttons (retriggerable switches)
    case 42:
        // Close Door
        if (doDoor(line, closeDoor))
            changeSwitchTexture(line, 1);
        return true;

    case 43:
        // Lower Ceiling to Floor
        if (doCeiling(line, lowerToFloor))
            changeSwitchTexture(line, 1);
        return true;

    case 45:
        // Lower Floor to Surrounding floor height
        if (doFloor(line, lowerFloor))
            changeSwitchTexture(line, 1);
        return true;

    case 60:
        // Lower Floor to Lowest
        if (doFloor(line, lowerFloorToLowest))
            changeSwitchTexture(line, 1);
        return true;

    case 61:
        // Open Door
        if (doDoor(line, openDoor))
            changeSwitchTexture(line, 1);
        return true;

    case 62:
        // PlatDownWaitUpStay
        if (doPlat(line, downWaitUpStay, 1))
            changeSwitchTexture(line, 1);
        return true;

    case 63:
        // Raise Door
        if (doDoor(line, normal))
            changeSwitchTexture(line, 1);
        return true;

    case 64:
        // Raise Floor to ceiling
        if (doFloor(line, raiseFloor))
            changeSwitchTexture(line, 1);
        return true;

    case 66:
        // Raise Floor 24 and change texture
        if (doPlat(line, raiseAndChange, 24))
            changeSwitchTexture(line, 1);
        return true;

    case 67:
        // Raise Floor 32 and change texture
        if (doPlat(line, raiseAndChange, 32))
            changeSwitchTexture(line, 1);
        return true;

    case 65:
        // Raise Floor Crush
        if (doFloor(line, raiseFloorCrush))
            changeSwitchTexture(line, 1);
        return true;

    case 68:
        // Raise Plat to next highest floor and change texture
        if (doPlat(line, raiseToNearestAndChange, 0))
            changeSwitchTexture(line, 1);
        return true;

    case 69:
        // Raise Floor to next highest floor
        if (doFloor(line, raiseFloorToNearest))
            changeSwitchTexture(line, 1);
        return true;

    case 70:
        // Turbo Lower Floor
        if (doFloor(line, turboLower))
            changeSwitchTexture(line, 1);
        return true;

    case 114:
        // Blazing Door Raise (faster than TURBO!)
        if (doDoor(line, blazeRaise))
            changeSwitchTexture(line, 1);
        return true;

    case 115:
        // Blazing Door Open (faster than TURBO!)
        if (doDoor(line, blazeOpen))
            changeSwitchTexture(line, 1);
        return true;

    case 116:
        // Blazing Door Close (faster than TURBO!)
        if (doDoor(line, blazeClose))
            changeSwitchTexture(line, 1);
        return true;

    case 123:
        // Blazing PlatDownWaitUpStay
        if (doPlat(line, blazeDWUS, 0))
            changeSwitchTexture(line, 1);
        return true;

    case 132:
        // Raise Floor Turbo
        if (doFloor(line, raiseFloorTurbo))
            changeSwitchTexture(line, 1);
        return true;

    case 99:
        // BlzOpenDoor BLUE
    case 134:
        // BlzOpenDoor RED
    case 136:
        // BlzOpenDoor YELLOW
        if (doLockedDoor(line, blazeOpen, thing))
            changeSwitchTexture(line, 1);
        return true;

    case 138:
        // Light Turn On
        lightTurnOn(line, 255);
        changeSwitchTexture(line, 1);
        return true;

    case 139:
        // Light Turn Off
        lightTurnOn(line, 35);
        changeSwitchTexture(line, 1);
        return true;
    }
    return !bossaction;
}

bool PlayManager::ceilingActive(const Sector* sector) const {
    return sector->m_ceilingdata != nullptr || (m_game->hasDemoCompatibility() && sector->m_floordata != nullptr);
}

bool PlayManager::floorActive(const Sector* sector) const {
    return sector->m_floordata != nullptr || (m_game->hasDemoCompatibility() && sector->m_ceilingdata != nullptr);
}

bool PlayManager::canUnlockGenDoor(Linedef* line, Player* player) {
    // does this line special distinguish between skulls and keys?
    int skulliscard = (line->special & LockedNKeys) >> LockedNKeysShift;

    // determine for each case of lock type if player's keys are adequate
    switch ((line->special & LockedKey) >> LockedKeyShift) {
    case AnyKey:
        if (!player->cards[it_redcard] && !player->cards[it_redskull] && !player->cards[it_bluecard] &&
            !player->cards[it_blueskull] && !player->cards[it_yellowcard] && !player->cards[it_yellowskull]) {
            // dsda_AddPlayerMessage(s_PD_ANY, player);
            player->startSound(sfx_oof);
            return false;
        }
        break;
    case RCard:
        if (!player->cards[it_redcard] && (!skulliscard || !player->cards[it_redskull])) {
            // dsda_AddPlayerMessage(skulliscard ? s_PD_REDK : s_PD_REDC, player);
            player->startSound(sfx_oof);
            return false;
        }
        break;
    case BCard:
        if (!player->cards[it_bluecard] && (!skulliscard || !player->cards[it_blueskull])) {
            // dsda_AddPlayerMessage(skulliscard ? s_PD_BLUEK : s_PD_BLUEC, player);
            player->startSound(sfx_oof);
            return false;
        }
        break;
    case YCard:
        if (!player->cards[it_yellowcard] && (!skulliscard || !player->cards[it_yellowskull])) {
            // dsda_AddPlayerMessage(skulliscard ? s_PD_YELLOWK : s_PD_YELLOWC, player);
            player->startSound(sfx_oof);
            return false;
        }
        break;
    case RSkull:
        if (!player->cards[it_redskull] && (!skulliscard || !player->cards[it_redcard])) {
            // dsda_AddPlayerMessage(skulliscard ? s_PD_REDK : s_PD_REDS, player);
            player->startSound(sfx_oof);
            return false;
        }
        break;
    case BSkull:
        if (!player->cards[it_blueskull] && (!skulliscard || !player->cards[it_bluecard])) {
            // dsda_AddPlayerMessage(skulliscard ? s_PD_BLUEK : s_PD_BLUES, player);
            player->startSound(sfx_oof);
            return false;
        }
        break;
    case YSkull:
        if (!player->cards[it_yellowskull] && (!skulliscard || !player->cards[it_yellowcard])) {
            // dsda_AddPlayerMessage(skulliscard ? s_PD_YELLOWK : s_PD_YELLOWS, player);
            player->startSound(sfx_oof);
            return false;
        }
        break;
    case AllKeys:
        if (!skulliscard &&
            (!player->cards[it_redcard] || !player->cards[it_redskull] || !player->cards[it_bluecard] ||
             !player->cards[it_blueskull] || !player->cards[it_yellowcard] || !player->cards[it_yellowskull])) {
            // dsda_AddPlayerMessage(s_PD_ALL6, player);
            player->startSound(sfx_oof);
            return false;
        }
        if (skulliscard &&
            ((!player->cards[it_redcard] && !player->cards[it_redskull]) ||
             (!player->cards[it_bluecard] && !player->cards[it_blueskull]) ||
             // e6y
             // Compatibility with buggy MBF behavior when 3-key door works with only 2 keys
             // There is no more desync on 10sector.wad\ts27-137.lmp
             // http://www.doomworld.com/tas/ts27-137.zip
             (!player->cards[it_yellowcard] &&
              (m_game->m_compLevel == mbf_compatibility &&
                       !m_game->m_prboomComp[PC_FORCE_CORRECT_CODE_FOR_3_KEYS_DOORS_IN_MBF].state
                   ? player->cards[it_yellowskull]
                   : !player->cards[it_yellowskull])))) {
            // dsda_AddPlayerMessage(s_PD_ALL3, player);
            player->startSound(sfx_oof);
            return false;
        }
        break;
    }
    return true;
}

void PlayManager::spawnPuff(Fixed x, Fixed y, Fixed z) {
    // if (raven) TODO raven
    //     return Raven_P_SpawnPuff(x, y, z);

    // killough 5/5/98: remove dependence on order of evaluation:
    int t = m_game->m_rng.random(pr_spawnpuff);
    z += (t - m_game->m_rng.random(pr_spawnpuff)) << 10;

    auto th = spawnMobj(x, y, z, MT_PUFF);
    th->momz = FRACUNIT;
    th->tics -= m_game->m_rng.random(pr_spawnpuff) & 3;

    if (th->tics < 1)
        th->tics = 1;

    // don't make punches spark on the wall

    if (m_game->m_map.m_attackRange == MELEERANGE)
        th->setState(S_PUFF3);
}

void PlayManager::removeActivePlat(Plat* plat) {
    plat->sector->m_floordata = nullptr;
    // P_TagFinished(plat->sector->tag); TODO acs
    removeThinker(plat->shared_from_this());
    std::erase(m_activePlats, plat);
}

void PlayManager::removeActiveCeiling(Ceiling* ceiling) {
    ceiling->sector->m_ceilingdata = nullptr;
    removeThinker(ceiling->shared_from_this());
    // P_TagFinished(plat->sector->tag); TODO acs
    std::erase(m_activeCeilings, ceiling);
}

int PlayManager::stopPlat(Linedef* line) {
    for (Plat* plat : m_activePlats) {
        if (!(plat->status != in_stasis && plat->tag == line->special_args[0]))
            continue;
        plat->oldstatus = plat->status;
        plat->status = in_stasis;
    }
    return 1;
}

void PlayManager::activateInStasis(int tag) {
    for (Plat* plat : m_activePlats) {
        if (!(plat->tag == tag && plat->status == in_stasis))
            continue;
        if (plat->type == toggleUpDn)
            plat->status = plat->oldstatus == up ? down : up;
        else
            plat->status = plat->oldstatus;
    }
}

int PlayManager::activateInStasisCeiling(int tag) {
    int rtn = 0;

    for (Ceiling* ceiling : m_activeCeilings) {
        if (ceiling->tag == tag && ceiling->direction == 0) {
            ceiling->direction = ceiling->olddirection;
            rtn = 1;
        }
    }

    return rtn;
}

int PlayManager::doPlat(Linedef* line, PlatType type, int amount) {
    int rtn = 0;

    // Activate all <type> plats that are in_stasis
    switch (type) {
    case perpetualRaise:
        activateInStasis(line->special_args[0]);
        break;

    case toggleUpDn:
        activateInStasis(line->special_args[0]);
        rtn = 1;
        break;

    default:
        break;
    }

    // act on all sectors tagged the same as the activating linedef
    for (Sector* sec : m_game->m_map.getSectorsForTag(line->special_args[0])) {
        // don't start a second floor function if already moving
        if (floorActive(sec)) //jff 2/23/98 multiple thinkers
            continue;

        // Create a thinker
        rtn = 1;
        auto plat = std::make_shared<Plat>(m_game);
        addThinker(plat);

        plat->type = type;
        plat->sector = sec;
        plat->sector->m_floordata = plat.get(); //jff 2/23/98 multiple thinkers
        plat->crush = NO_CRUSH;
        plat->tag = line->special_args[0];

        //jff 1/26/98 Avoid raise plat bouncing a head off a ceiling and then
        //going down forever -- default low to plat height when triggered
        plat->low = sec->floorheight; // heretic_note: not in heretic

        // set up plat according to type
        switch (type) {
        case raiseToNearestAndChange:
            plat->speed = PLATSPEED / 2;
            sec->floorpic = m_game->m_map.m_sidedefs[line->sidenum[0]].sector->floorpic;
            plat->high = findNextHighestFloor(sec, sec->floorheight);
            plat->wait = 0;
            plat->status = up;
            sec->resetSpecial();

            m_game->startSectorSound(sec, m_game->m_sfxStnmovPlats);
            break;

        case raiseAndChange:
            plat->speed = PLATSPEED / 2;
            sec->floorpic = m_game->m_map.m_sidedefs[line->sidenum[0]].sector->floorpic;
            plat->high = sec->floorheight + amount * FRACUNIT;
            plat->wait = 0;
            plat->status = up;

            m_game->startSectorSound(sec, m_game->m_sfxStnmovPlats);
            break;

        case downWaitUpStay:
            plat->speed = PLATSPEED * 4;
            plat->low = findLowestFloorSurrounding(sec);

            if (plat->low > sec->floorheight)
                plat->low = sec->floorheight;

            plat->high = sec->floorheight;
            plat->wait = 35 * PLATWAIT;
            plat->status = down;
            m_game->startSectorSound(sec, m_game->m_sfxPstart);
            break;

        case blazeDWUS:
            plat->speed = PLATSPEED * 8;
            plat->low = findLowestFloorSurrounding(sec);

            if (plat->low > sec->floorheight)
                plat->low = sec->floorheight;

            plat->high = sec->floorheight;
            plat->wait = 35 * PLATWAIT;
            plat->status = down;
            m_game->startSectorSound(sec, sfx_pstart);
            break;

        case perpetualRaise:
            plat->speed = PLATSPEED;
            plat->low = findLowestFloorSurrounding(sec);

            if (plat->low > sec->floorheight)
                plat->low = sec->floorheight;

            plat->high = findHighestFloorSurrounding(sec);

            if (plat->high < sec->floorheight)
                plat->high = sec->floorheight;

            plat->wait = 35 * PLATWAIT;
            plat->status = PlatStatus(m_game->m_rng.random(pr_plats) & 1);

            m_game->startSectorSound(sec, m_game->m_sfxPstart);
            break;

        case toggleUpDn: //jff 3/14/98 add new type to support instant toggle
            plat->speed = PLATSPEED; //not used
            plat->wait = 35 * PLATWAIT; //not used
            plat->crush = DOOM_CRUSH; //jff 3/14/98 crush anything in the way

            // set up toggling between ceiling, floor inclusive
            plat->low = sec->ceilingheight;
            plat->high = sec->floorheight;
            plat->status = down;
            break;

        default:
            break;
        }
        m_activePlats.push_back(plat.get()); // add plat to list of active plats
    }
    return rtn;
}

bool PlayManager::isTwoSided(Linedef* line) {
    return (m_game->m_comp[comp_model]) ? line->flags & ML_TWOSIDED : line->sidenum[1] != NO_INDEX;
}

Sidedef* PlayManager::getSide(Linedef* line, int side) {
    return &m_game->m_map.m_sidedefs[line->sidenum[side]];
}

int PlayManager::doFloor(Linedef* line, FloorMoveType floortype) {
    int rtn = 0;

    for (Sector* sec : m_game->m_map.getSectorsForTag(line->special_args[0])) {
        if (floorActive(sec))
            continue;
        rtn = 1;
        auto floor = std::make_shared<Floor>(m_game);
        addThinker(floor);
        sec->m_floordata = floor.get(); //jff 2/22/98
        floor->type = floortype;
        floor->crush = NO_CRUSH;

        // setup the thinker according to the linedef type
        switch (floortype) {
        case lowerFloor:
            floor->direction = -1;
            floor->sector = sec;
            floor->speed = FLOORSPEED;
            floor->floordestheight = findHighestFloorSurrounding(sec);
            break;

            //jff 02/03/30 support lowering floor by 24 absolute
        case lowerFloor24:
            floor->direction = -1;
            floor->sector = sec;
            floor->speed = FLOORSPEED;
            floor->floordestheight = floor->sector->floorheight + 24 * FRACUNIT;
            break;

            //jff 02/03/30 support lowering floor by 32 absolute (fast)
        case lowerFloor32Turbo:
            floor->direction = -1;
            floor->sector = sec;
            floor->speed = FLOORSPEED * 4;
            floor->floordestheight = floor->sector->floorheight + 32 * FRACUNIT;
            break;

        case lowerFloorToLowest:
            floor->direction = -1;
            floor->sector = sec;
            floor->speed = FLOORSPEED;
            floor->floordestheight = findLowestFloorSurrounding(sec);
            break;

            //jff 02/03/30 support lowering floor to next lowest floor
        case lowerFloorToNearest:
            floor->direction = -1;
            floor->sector = sec;
            floor->speed = FLOORSPEED;
            floor->floordestheight = findNextLowestFloor(sec, floor->sector->floorheight);
            break;

        case turboLower:
            floor->direction = -1;
            floor->sector = sec;
            floor->speed = FLOORSPEED * 4;
            floor->floordestheight = findHighestFloorSurrounding(sec);
            if (m_game->m_compLevel == doom_12_compatibility || floor->floordestheight != sec->floorheight)
                floor->floordestheight += 8 * FRACUNIT;
            break;

        case raiseFloorCrush:
            floor->crush = DOOM_CRUSH;
            // fallthrough
        case raiseFloor:
            floor->direction = 1;
            floor->sector = sec;
            floor->speed = FLOORSPEED;
            floor->floordestheight = findLowestCeilingSurrounding(sec);
            if (floor->floordestheight > sec->ceilingheight)
                floor->floordestheight = sec->ceilingheight;
            floor->floordestheight -= (8 * FRACUNIT) * (floortype == raiseFloorCrush);
            break;

        case raiseFloorTurbo:
            floor->direction = 1;
            floor->sector = sec;
            floor->speed = FLOORSPEED * 4;
            floor->floordestheight = findNextHighestFloor(sec, sec->floorheight);
            break;

        case raiseFloorToNearest:
            floor->direction = 1;
            floor->sector = sec;
            floor->speed = FLOORSPEED;
            floor->floordestheight = findNextHighestFloor(sec, sec->floorheight);
            break;

        case raiseFloor24:
            floor->direction = 1;
            floor->sector = sec;
            floor->speed = FLOORSPEED;
            floor->floordestheight = floor->sector->floorheight + 24 * FRACUNIT;
            break;

            // jff 2/03/30 support straight raise by 32 (fast)
        case raiseFloor32Turbo:
            floor->direction = 1;
            floor->sector = sec;
            floor->speed = FLOORSPEED * 4;
            floor->floordestheight = floor->sector->floorheight + 32 * FRACUNIT;
            break;

        case raiseFloor512:
            floor->direction = 1;
            floor->sector = sec;
            floor->speed = FLOORSPEED;
            floor->floordestheight = floor->sector->floorheight + 512 * FRACUNIT;
            break;

        case raiseFloor24AndChange:
            floor->direction = 1;
            floor->sector = sec;
            floor->speed = FLOORSPEED;
            floor->floordestheight = floor->sector->floorheight + 24 * FRACUNIT;
            sec->floorpic = line->frontsector->floorpic;
            sec->copySpecial(*line->frontsector);
            break;

        case raiseToTexture: {
            int minsize = INT_MAX;
            Sidedef* side;

            /* jff 3/13/98 no ovf */
            if (!m_game->m_comp[comp_model])
                minsize = 32000 << FRACBITS;
            floor->direction = 1;
            floor->sector = sec;
            floor->speed = FLOORSPEED;
            for (Linedef* line : sec->m_lines) {
                if (isTwoSided(line)) {
                    side = getSide(line, 0);
                    // jff 8/14/98 don't scan texture 0, its not real
                    if (side->bottomtexture.m_texture ||
                        (m_game->m_comp[comp_model] && !side->bottomtexture.m_texture)) {
                        uint32_t height =
                            side->bottomtexture.m_texture ? side->bottomtexture.m_texture->getHeight() : 0;
                        if ((height << FRACBITS) < minsize)
                            minsize = height << FRACBITS;
                    }
                    side = getSide(line, 1);
                    // jff 8/14/98 don't scan texture 0, its not real
                    if (side->bottomtexture.m_texture ||
                        (m_game->m_comp[comp_model] && !side->bottomtexture.m_texture)) {
                        uint32_t height =
                            side->bottomtexture.m_texture ? side->bottomtexture.m_texture->getHeight() : 0;
                        if ((height << FRACBITS) < minsize)
                            minsize = height << FRACBITS;
                    }
                }
            }
            if (m_game->m_comp[comp_model])
                floor->floordestheight = floor->sector->floorheight + minsize;
            else {
                floor->floordestheight = (floor->sector->floorheight >> FRACBITS) + (minsize >> FRACBITS);
                if (floor->floordestheight > 32000)
                    floor->floordestheight = 32000; //jff 3/13/98 do not
                floor->floordestheight.m_value <<= FRACBITS; // allow height overflow
            }
        } break;

        case lowerAndChange:
            floor->direction = -1;
            floor->sector = sec;
            floor->speed = FLOORSPEED;
            floor->floordestheight = findLowestFloorSurrounding(sec);
            floor->texture = sec->floorpic;

            // jff 1/24/98 make sure floor->newspecial gets initialized
            // in case no surrounding sector is at floordestheight
            // --> should not affect compatibility <--
            floor->newspecial.copySpecial(*sec);

            //jff 5/23/98 use model subroutine to unify fixes and handling
            sec = findModelFloorSector(floor->floordestheight, sec);
            if (sec) {
                floor->texture = sec->floorpic;
                floor->newspecial.copySpecial(*sec);
            }
            break;
        default:
            break;
        }
    }
    return rtn;
}

int PlayManager::doCeiling(Linedef* line, CeilingType type) {
    int rtn = 0;

    // Reactivate in-stasis ceilings...for certain types.
    // This restarts a crusher after it has been stopped
    switch (type) {
    case fastCrushAndRaise:
    case silentCrushAndRaise:
    case crushAndRaise:
        //jff 4/5/98 return if activated
        rtn = activateInStasisCeiling(line->special_args[0]); // heretic_note: rtn not set in heretic
    default:
        break;
    }

    for (auto& sec : m_game->m_map.getSectorsForTag(line->special_args[0])) {
        if (ceilingActive(sec)) {
            continue;
        }
        rtn = 1;
        auto ceiling = std::make_shared<Ceiling>(m_game);
        addThinker(ceiling);
        sec->m_ceilingdata = ceiling.get(); //jff 2/22/98
        ceiling->sector = sec;
        ceiling->crush = NO_CRUSH;

        // setup ceiling structure according to type of function
        switch (type) {
        case fastCrushAndRaise:
            ceiling->crush = DOOM_CRUSH;
            ceiling->topheight = sec->ceilingheight;
            ceiling->bottomheight = sec->floorheight + (8 * FRACUNIT);
            ceiling->direction = -1;
            ceiling->speed = CEILSPEED * 2;
            break;

        case silentCrushAndRaise:
            ceiling->silent = 1;
        case crushAndRaise:
            ceiling->crush = DOOM_CRUSH;
            ceiling->topheight = sec->ceilingheight;
            // fallthrough
        case lowerAndCrush:
        case lowerToFloor:
            ceiling->bottomheight = sec->floorheight;
            if (type != lowerToFloor)
                ceiling->bottomheight += 8 * FRACUNIT;
            ceiling->direction = -1;
            ceiling->speed = CEILSPEED;
            break;

        case raiseToHighest:
            ceiling->topheight = findHighestCeilingSurrounding(sec);
            ceiling->direction = 1;
            ceiling->speed = CEILSPEED;
            break;

        case lowerToLowest:
            ceiling->bottomheight = findLowestCeilingSurrounding(sec);
            ceiling->direction = -1;
            ceiling->speed = CEILSPEED;
            break;

        case lowerToMaxFloor:
            ceiling->bottomheight = findHighestFloorSurrounding(sec);
            ceiling->direction = -1;
            ceiling->speed = CEILSPEED;
            break;

        default:
            break;
        }

        // add the ceiling to the active list
        ceiling->tag = sec->tag;
        ceiling->type = type;
        m_activeCeilings.push_back(ceiling.get());
    }

    return rtn;
}

int PlayManager::doGenFloor(Linedef* line) {
    unsigned value = (unsigned)line->special - GenFloorBase;

    // parse the bit fields in the line's special type

    int Crsh = (value & FloorCrush) >> FloorCrushShift;
    int ChgT = (value & FloorChange) >> FloorChangeShift;
    int Targ = (value & FloorTarget) >> FloorTargetShift;
    int Dirn = (value & FloorDirection) >> FloorDirectionShift;
    int ChgM = (value & FloorModel) >> FloorModelShift;
    int Sped = (value & FloorSpeed) >> FloorSpeedShift;
    int Trig = (value & TriggerType) >> TriggerTypeShift;

    int rtn = 0;

    if ((Trig == PushOnce || Trig == PushMany) && !(line->backsector)) {
        return rtn;
    }

    for (Sector* sec : findGenLinSectors((TriggerKind)Trig, line)) {
        // Do not start another function if floor already moving
        if (floorActive(sec))
            continue;

        // new floor thinker
        rtn = 1;
        auto floor = std::make_shared<Floor>(m_game);
        addThinker(floor);
        sec->m_floordata = floor.get();
        floor->crush = (Crsh ? DOOM_CRUSH : NO_CRUSH);
        floor->direction = Dirn ? 1 : -1;
        floor->sector = sec;
        floor->texture = sec->floorpic;
        floor->newspecial.copySpecial(*sec);
        floor->type = genFloor;

        // set the speed of motion
        switch (Sped) {
        case SpeedSlow:
            floor->speed = FLOORSPEED;
            break;
        case SpeedNormal:
            floor->speed = FLOORSPEED * 2;
            break;
        case SpeedFast:
            floor->speed = FLOORSPEED * 4;
            break;
        case SpeedTurbo:
            floor->speed = FLOORSPEED * 8;
            break;
        default:
            break;
        }

        // set the destination height
        switch (Targ) {
        case FtoHnF:
            floor->floordestheight = findHighestFloorSurrounding(sec);
            break;
        case FtoLnF:
            floor->floordestheight = findLowestFloorSurrounding(sec);
            break;
        case FtoNnF:
            floor->floordestheight =
                Dirn ? findNextHighestFloor(sec, sec->floorheight) : findNextLowestFloor(sec, sec->floorheight);
            break;
        case FtoLnC:
            floor->floordestheight = findLowestCeilingSurrounding(sec);
            break;
        case FtoC:
            floor->floordestheight = sec->ceilingheight;
            break;
        case FbyST:
            floor->floordestheight = (floor->sector->floorheight >> FRACBITS) +
                floor->direction * (findShortestTextureAround(sec) >> FRACBITS);
            if (floor->floordestheight > 32000) //jff 3/13/98 prevent overflow
                floor->floordestheight = 32000; // wraparound in floor height
            if (floor->floordestheight < -32000)
                floor->floordestheight = -32000;
            floor->floordestheight.m_value <<= FRACBITS;
            break;
        case Fby24:
            floor->floordestheight = floor->sector->floorheight + floor->direction * 24 * FRACUNIT;
            break;
        case Fby32:
            floor->floordestheight = floor->sector->floorheight + floor->direction * 32 * FRACUNIT;
            break;
        default:
            break;
        }

        // set texture/type change properties
        if (ChgT) // if a texture change is indicated
        {
            if (ChgM) // if a numeric model change
            {
                //jff 5/23/98 find model with ceiling at target height if target
                //is a ceiling type
                Sector* sec2 = (Targ == FtoLnC || Targ == FtoC) ? findModelCeilingSector(floor->floordestheight, sec)
                                                                : findModelFloorSector(floor->floordestheight, sec);
                if (sec2) {
                    floor->texture = sec2->floorpic;
                    switch (ChgT) {
                    case FChgZero: // zero type
                        floor->newspecial.resetSpecial();
                        floor->type = genFloorChg0;
                        break;
                    case FChgTyp: // copy type
                        floor->newspecial.copySpecial(*sec2);
                        floor->type = genFloorChgT;
                        break;
                    case FChgTxt: // leave type be
                        floor->type = genFloorChg;
                        break;
                    default:
                        break;
                    }
                }
            } else // else if a trigger model change
            {
                floor->texture = line->frontsector->floorpic;
                switch (ChgT) {
                case FChgZero: // zero type
                    floor->newspecial.resetSpecial();
                    floor->type = genFloorChg0;
                    break;
                case FChgTyp: // copy type
                    floor->newspecial.copySpecial(*line->frontsector);
                    floor->type = genFloorChgT;
                    break;
                case FChgTxt: // leave type be
                    floor->type = genFloorChg;
                default:
                    break;
                }
            }
        }
    }
    return rtn;
}

int PlayManager::doGenCeiling(Linedef* line) {
    unsigned value = (unsigned)line->special - GenCeilingBase;

    // parse the bit fields in the line's special type

    int Crsh = (value & CeilingCrush) >> CeilingCrushShift;
    int ChgT = (value & CeilingChange) >> CeilingChangeShift;
    int Targ = (value & CeilingTarget) >> CeilingTargetShift;
    int Dirn = (value & CeilingDirection) >> CeilingDirectionShift;
    int ChgM = (value & CeilingModel) >> CeilingModelShift;
    int Sped = (value & CeilingSpeed) >> CeilingSpeedShift;
    int Trig = (value & TriggerType) >> TriggerTypeShift;

    int rtn = 0;

    if ((Trig == PushOnce || Trig == PushMany) && !(line->backsector)) {
        return rtn;
    }

    for (Sector* sec : findGenLinSectors((TriggerKind)Trig, line)) {
        // Do not start another function if ceiling already moving
        if (ceilingActive(sec)) //jff 2/22/98
            continue;

        // new ceiling thinker
        rtn = 1;
        auto ceiling = std::make_shared<Ceiling>(m_game);
        addThinker(ceiling);
        sec->m_ceilingdata = ceiling.get(); //jff 2/22/98
        ceiling->crush = (Crsh ? DOOM_CRUSH : NO_CRUSH);
        ceiling->direction = Dirn ? 1 : -1;
        ceiling->sector = sec;
        ceiling->texture = sec->ceilingpic;
        ceiling->newspecial.copySpecial(*sec);
        ceiling->tag = sec->tag;
        ceiling->type = genCeiling;

        // set speed of motion
        switch (Sped) {
        case SpeedSlow:
            ceiling->speed = CEILSPEED;
            break;
        case SpeedNormal:
            ceiling->speed = CEILSPEED * 2;
            break;
        case SpeedFast:
            ceiling->speed = CEILSPEED * 4;
            break;
        case SpeedTurbo:
            ceiling->speed = CEILSPEED * 8;
            break;
        default:
            break;
        }

        // set destination target height
        Fixed targheight = sec->ceilingheight;
        switch (Targ) {
        case CtoHnC:
            targheight = findHighestCeilingSurrounding(sec);
            break;
        case CtoLnC:
            targheight = findLowestCeilingSurrounding(sec);
            break;
        case CtoNnC:
            targheight =
                Dirn ? findNextHighestCeiling(sec, sec->ceilingheight) : findNextLowestCeiling(sec, sec->ceilingheight);
            break;
        case CtoHnF:
            targheight = findHighestFloorSurrounding(sec);
            break;
        case CtoF:
            targheight = sec->floorheight;
            break;
        case CbyST:
            targheight = (ceiling->sector->ceilingheight >> FRACBITS) +
                ceiling->direction * (findShortestUpperAround(sec) >> FRACBITS);
            if (targheight > 32000) //jff 3/13/98 prevent overflow
                targheight = 32000; // wraparound in ceiling height
            if (targheight < -32000)
                targheight = -32000;
            targheight.m_value <<= FRACBITS;
            break;
        case Cby24:
            targheight = ceiling->sector->ceilingheight + ceiling->direction * 24 * FRACUNIT;
            break;
        case Cby32:
            targheight = ceiling->sector->ceilingheight + ceiling->direction * 32 * FRACUNIT;
            break;
        default:
            break;
        }
        if (Dirn)
            ceiling->topheight = targheight;
        else
            ceiling->bottomheight = targheight;

        // set texture/type change properties
        if (ChgT) // if a texture change is indicated
        {
            if (ChgM) // if a numeric model change
            {
                //jff 5/23/98 find model with floor at target height if target
                //is a floor type
                Sector* sec2 = (Targ == CtoHnF || Targ == CtoF) ? findModelFloorSector(targheight, sec)
                                                                : findModelCeilingSector(targheight, sec);
                if (sec2) {
                    ceiling->texture = sec->ceilingpic;
                    switch (ChgT) {
                    case CChgZero: // type is zeroed
                        ceiling->newspecial.resetSpecial();
                        ceiling->type = genCeilingChg0;
                        break;
                    case CChgTyp: // type is copied
                        ceiling->newspecial.copySpecial(*sec2);
                        ceiling->type = genCeilingChgT;
                        break;
                    case CChgTxt: // type is left alone
                        ceiling->type = genCeilingChg;
                        break;
                    default:
                        break;
                    }
                }
            } else // else if a trigger model change
            {
                ceiling->texture = line->frontsector->ceilingpic;
                switch (ChgT) {
                case CChgZero: // type is zeroed
                    ceiling->newspecial.resetSpecial();
                    ceiling->type = genCeilingChg0;
                    break;
                case CChgTyp: // type is copied
                    ceiling->newspecial.copySpecial(*line->frontsector);
                    ceiling->type = genCeilingChgT;
                    break;
                case CChgTxt: // type is left alone
                    ceiling->type = genCeilingChg;
                    break;
                default:
                    break;
                }
            }
        }
        m_activeCeilings.push_back(ceiling.get());
    }
    return rtn;
}

int PlayManager::ceilingCrushStop(Linedef* line) {
    int rtn = 0;

    for (Ceiling* ceiling : m_activeCeilings) {
        if (ceiling->direction != 0 && ceiling->tag == line->special_args[0]) {
            ceiling->olddirection = ceiling->direction;
            ceiling->direction = 0;
            rtn = 1;
        }
    }
    return rtn;
}

int PlayManager::doGenDoor(Linedef* line) {
    unsigned value = (unsigned)line->special - GenDoorBase;

    // parse the bit fields in the line's special type

    int Dely = (value & DoorDelay) >> DoorDelayShift;
    int Kind = (value & DoorKind) >> DoorKindShift;
    int Sped = (value & DoorSpeed) >> DoorSpeedShift;
    int Trig = (value & TriggerType) >> TriggerTypeShift;

    int rtn = 0;

    if ((Trig == PushOnce || Trig == PushMany) && !(line->backsector)) {
        return rtn;
    }

    for (Sector* sec : findGenLinSectors((TriggerKind)Trig, line)) {
        // Do not start another function if ceiling already moving
        if (ceilingActive(sec)) //jff 2/22/98
            continue;

        // new door thinker
        rtn = 1;
        auto door = std::make_shared<Door>(m_game);
        addThinker(door);
        sec->m_ceilingdata = door.get(); //jff 2/22/98

        door->sector = sec;
        // setup delay for door remaining open/closed
        switch (Dely) {
        default:
        case 0:
            door->topwait = 35;
            break;
        case 1:
            door->topwait = VDOORWAIT;
            break;
        case 2:
            door->topwait = 2 * VDOORWAIT;
            break;
        case 3:
            door->topwait = 7 * VDOORWAIT;
            break;
        }

        // setup speed of door motion
        switch (Sped) {
        default:
        case SpeedSlow:
            door->speed = VDOORSPEED;
            break;
        case SpeedNormal:
            door->speed = VDOORSPEED * 2;
            break;
        case SpeedFast:
            door->speed = VDOORSPEED * 4;
            break;
        case SpeedTurbo:
            door->speed = VDOORSPEED * 8;
            break;
        }
        door->line = line; // jff 1/31/98 remember line that triggered us

        /* killough 10/98: implement gradual lighting */
        door->lighttag = !m_game->m_comp[comp_doorlight] && (line->special & 6) == 6 && line->special > GenLockedBase
            ? line->special_args[0]
            : 0;

        // set kind of door, whether it opens then close, opens, closes etc.
        // assign target heights accordingly
        switch (Kind) {
        case OdCDoor:
            door->direction = 1;
            door->topheight = findLowestCeilingSurrounding(sec);
            door->topheight -= 4 * FRACUNIT;
            if (door->topheight != sec->ceilingheight)
                m_game->startSectorSound(door->sector,
                                         Sped >= SpeedFast || m_game->m_comp[comp_sound] ? sfx_bdopn : sfx_doropn);
            door->type = Sped >= SpeedFast ? genBlazeRaise : genRaise;
            break;
        case ODoor:
            door->direction = 1;
            door->topheight = findLowestCeilingSurrounding(sec);
            door->topheight -= 4 * FRACUNIT;
            if (door->topheight != sec->ceilingheight)
                m_game->startSectorSound(door->sector,
                                         Sped >= SpeedFast || m_game->m_comp[comp_sound] ? sfx_bdopn : sfx_doropn);
            door->type = Sped >= SpeedFast ? genBlazeOpen : genOpen;
            break;
        case CdODoor:
            door->topheight = sec->ceilingheight;
            door->direction = -1;
            m_game->startSectorSound(door->sector,
                                     Sped >= SpeedFast && !m_game->m_comp[comp_sound] ? sfx_bdcls : sfx_dorcls);
            door->type = Sped >= SpeedFast ? genBlazeCdO : genCdO;
            break;
        case CDoor:
            door->topheight = findLowestCeilingSurrounding(sec);
            door->topheight -= 4 * FRACUNIT;
            door->direction = -1;
            m_game->startSectorSound(door->sector,
                                     Sped >= SpeedFast && !m_game->m_comp[comp_sound] ? sfx_bdcls : sfx_dorcls);
            door->type = Sped >= SpeedFast ? genBlazeClose : genClose;
            break;
        default:
            break;
        }
    }
    return rtn;
}

int PlayManager::doGenLift(Linedef* line) {
    unsigned value = (unsigned)line->special - GenLiftBase;

    // parse the bit fields in the line's special type

    int Targ = (value & LiftTarget) >> LiftTargetShift;
    int Dely = (value & LiftDelay) >> LiftDelayShift;
    int Sped = (value & LiftSpeed) >> LiftSpeedShift;
    int Trig = (value & TriggerType) >> TriggerTypeShift;

    int rtn = 0;

    // Activate all <type> plats that are in_stasis

    if (Targ == LnF2HnF)
        activateInStasis(line->special_args[0]);

    if ((Trig == PushOnce || Trig == PushMany) && !(line->backsector)) {
        return rtn;
    }

    for (Sector* sec : findGenLinSectors((TriggerKind)Trig, line)) {
        // Do not start another function if floor already moving
        if (floorActive(sec))
            continue;

        // Setup the plat thinker
        rtn = 1;
        auto plat = std::make_shared<Plat>(m_game);
        addThinker(plat);

        plat->sector = sec;
        plat->sector->m_floordata = plat.get();
        plat->crush = NO_CRUSH;
        plat->tag = line->special_args[0];

        plat->type = genLift;
        plat->high = sec->floorheight;
        plat->status = down;

        // setup the target destination height
        switch (Targ) {
        case F2LnF:
            plat->low = findLowestFloorSurrounding(sec);
            if (plat->low > sec->floorheight)
                plat->low = sec->floorheight;
            break;
        case F2NnF:
            plat->low = findNextLowestFloor(sec, sec->floorheight);
            break;
        case F2LnC:
            plat->low = findLowestCeilingSurrounding(sec);
            if (plat->low > sec->floorheight)
                plat->low = sec->floorheight;
            break;
        case LnF2HnF:
            plat->type = genPerpetual;
            plat->low = findLowestFloorSurrounding(sec);
            if (plat->low > sec->floorheight)
                plat->low = sec->floorheight;
            plat->high = findHighestFloorSurrounding(sec);
            if (plat->high < sec->floorheight)
                plat->high = sec->floorheight;
            plat->status = PlatStatus(m_game->m_rng.random(pr_genlift) & 1);
            break;
        default:
            break;
        }

        // setup the speed of motion
        switch (Sped) {
        case SpeedSlow:
            plat->speed = PLATSPEED * 2;
            break;
        case SpeedNormal:
            plat->speed = PLATSPEED * 4;
            break;
        case SpeedFast:
            plat->speed = PLATSPEED * 8;
            break;
        case SpeedTurbo:
            plat->speed = PLATSPEED * 16;
            break;
        default:
            break;
        }

        // setup the delay time before the floor returns
        switch (Dely) {
        case 0:
            plat->wait = 1 * 35;
            break;
        case 1:
            plat->wait = PLATWAIT * 35;
            break;
        case 2:
            plat->wait = 5 * 35;
            break;
        case 3:
            plat->wait = 10 * 35;
            break;
        }

        m_game->startSectorSound(sec, sfx_pstart);
        m_activePlats.push_back(plat.get()); // add this plat to the list of active plats
    }
    return rtn;
}

int PlayManager::doLockedDoor(Linedef* line, DoorType type, Mobj* thing) {
    // only players can open locked doors
    Player* p = thing->player;
    if (!p)
        return 0;

    // check type of linedef, and if key is possessed to open it
    switch (line->special) {
    case 99: // Blue Lock
    case 133:
        if (!p->cards[it_bluecard] && !p->cards[it_blueskull]) {
            // dsda_AddPlayerMessage(s_PD_BLUEO, p);
            p->startSound(sfx_oof);
            return 0;
        }
        break;

    case 134: // Red Lock
    case 135:
        if (!p->cards[it_redcard] && !p->cards[it_redskull]) {
            // dsda_AddPlayerMessage(s_PD_REDO, p);
            p->startSound(sfx_oof);
            return 0;
        }
        break;

    case 136: // Yellow Lock
    case 137:
        if (!p->cards[it_yellowcard] && !p->cards[it_yellowskull]) {
            // dsda_AddPlayerMessage(s_PD_YELLOWO, p);
            p->startSound(sfx_oof);
            return 0;
        }
        break;
    }

    // got the key, so open the door
    return doDoor(line, type);
}

int PlayManager::doGenLockedDoor(Linedef* line) {
    unsigned value = (unsigned)line->special - GenLockedBase;

    // parse the bit fields in the line's special type

    int Kind = (value & LockedKind) >> LockedKindShift;
    int Sped = (value & LockedSpeed) >> LockedSpeedShift;
    int Trig = (value & TriggerType) >> TriggerTypeShift;

    int rtn = 0;

    if ((Trig == PushOnce || Trig == PushMany) && !(line->backsector)) {
        return rtn;
    }

    for (Sector* sec : findGenLinSectors((TriggerKind)Trig, line)) {
        // Do not start another function if ceiling already moving
        if (ceilingActive(sec)) //jff 2/22/98
            continue;

        // new door thinker
        rtn = 1;
        auto door = std::make_shared<Door>(m_game);
        addThinker(door);
        sec->m_ceilingdata = door.get(); //jff 2/22/98

        door->sector = sec;
        door->topwait = VDOORWAIT;
        door->line = line;
        door->topheight = findLowestCeilingSurrounding(sec);
        door->topheight -= 4 * FRACUNIT;
        door->direction = 1;

        /* killough 10/98: implement gradual lighting */
        door->lighttag = !m_game->m_comp[comp_doorlight] && (line->special & 6) == 6 && line->special > GenLockedBase
            ? line->special_args[0]
            : 0;

        // setup speed of door motion
        switch (Sped) {
        default:
        case SpeedSlow:
            door->type = Kind ? genOpen : genRaise;
            door->speed = VDOORSPEED;
            break;
        case SpeedNormal:
            door->type = Kind ? genOpen : genRaise;
            door->speed = VDOORSPEED * 2;
            break;
        case SpeedFast:
            door->type = Kind ? genBlazeOpen : genBlazeRaise;
            door->speed = VDOORSPEED * 4;
            break;
        case SpeedTurbo:
            door->type = Kind ? genBlazeOpen : genBlazeRaise;
            door->speed = VDOORSPEED * 8;

            break;
        }

        // killough 4/15/98: fix generalized door opening sounds
        // (previously they always had the blazing door close sound)
        m_game->startSectorSound(door->sector, door->speed >= VDOORSPEED * 4 ? sfx_bdopn : sfx_doropn);
    }
    return rtn;
}

int PlayManager::buildStairs(Linedef* line, StairType type) {
    /* cph 2001/09/22 - cleaned up this function to save my sanity. A separate
   * outer loop index makes the logic much cleared, and local variables moved
   * into the inner blocks helps too */
    int rtn = 0;

    // start a stair at each sector tagged the same as the linedef
    for (Sector* sec : m_game->m_map.getSectorsForTag(line->special_args[0])) {
        //e6y
        int oldsecnum = sec->m_sectorIndex;

        // don't start a stair if the first step's floor is already moving
        if (!floorActive(sec)) { //jff 2/22/98
            LumpTexture texture;
            int height;
            Fixed stairsize;
            Fixed speed;
            int crush;
            int ok;

            // create new floor thinker for first step
            rtn = 1;
            auto floor = std::make_shared<Floor>(m_game);
            addThinker(floor);
            sec->m_floordata = floor.get();
            floor->direction = 1;
            floor->sector = sec;
            floor->type = buildStair; //jff 3/31/98 do not leave uninited
            floor->crush = NO_CRUSH;
            crush = floor->crush;

            // set up the speed and stepsize according to the stairs type
            switch (type) {
            default: // killough -- prevent compiler warning
            case build8:
                speed = FLOORSPEED / 4;
                stairsize = 8 * FRACUNIT;
                if (!m_game->hasDemoCompatibility())
                    crush = NO_CRUSH; //jff 2/27/98 fix uninitialized crush field
                // e6y
                // Uninitialized crush field will not be equal to 0 or 1 (true)
                // with high probability. So, initialize it with any other value
                // There is no more desync on icarus.wad/ic29uv.lmp
                // http://competn.doom2.net/pub/sda/i-o/icuvlmps.zip
                // http://www.doomworld.com/idgames/index.php?id=5191
                else {
                    if (!m_game->m_prboomComp[PC_UNINITIALIZE_CRUSH_FIELD_FOR_STAIRS].state)
                        crush = STAIRS_UNINITIALIZED_CRUSH_FIELD_VALUE;
                }

                break;
            case turbo16:
                speed = FLOORSPEED * 4;
                stairsize = 16 * FRACUNIT;
                if (!m_game->hasDemoCompatibility())
                    crush = DOOM_CRUSH; //jff 2/27/98 fix uninitialized crush field
                // e6y
                // Uninitialized crush field will not be equal to 0 or 1 (true)
                // with high probability. So, initialize it with any other value
                else {
                    if (!m_game->m_prboomComp[PC_UNINITIALIZE_CRUSH_FIELD_FOR_STAIRS].state)
                        crush = STAIRS_UNINITIALIZED_CRUSH_FIELD_VALUE;
                }

                break;
            case heretic_build8:
                speed = FLOORSPEED;
                stairsize = 8 * FRACUNIT;
                crush = STAIRS_UNINITIALIZED_CRUSH_FIELD_VALUE; // heretic_note: I guess

                break;
            case heretic_turbo16:
                speed = FLOORSPEED;
                stairsize = 16 * FRACUNIT;
                crush = STAIRS_UNINITIALIZED_CRUSH_FIELD_VALUE; // heretic_note: I guess

                break;
            }
            floor->speed = speed;
            floor->crush = crush;
            height = sec->floorheight + stairsize;
            floor->floordestheight = height;

            texture = sec->floorpic;

            // Find next sector to raise
            //   1. Find 2-sided line with same sector side[0] (lowest numbered)
            //   2. Other side is the next sector to raise
            //   3. Unless already moving, or different texture, then stop building
            do {
                int i;
                ok = 0;

                for (i = 0; i < sec->m_lines.size(); i++) {
                    Sector* tsec = (sec->m_lines[i])->frontsector;
                    int newsecnum;
                    if (!((sec->m_lines[i])->flags & ML_TWOSIDED))
                        continue;

                    newsecnum = tsec->m_sectorIndex;

                    if (oldsecnum != newsecnum)
                        continue;

                    tsec = (sec->m_lines[i])->backsector;
                    if (!tsec)
                        continue; //jff 5/7/98 if no backside, continue
                    newsecnum = tsec->m_sectorIndex;

                    // if sector's floor is different texture, look for another
                    if (tsec->floorpic.m_name != texture.m_name)
                        continue;

                    /* jff 6/19/98 prevent double stepsize
                    * killough 10/98: intentionally left this way [MBF comment]
                    * cph 2001/02/06: stair bug fix should be controlled by comp_stairs,
                    *  except if we're emulating MBF which perversly reverted the fix
                    */
                    if (m_game->m_comp[comp_stairs] || m_game->m_compLevel == mbf_compatibility)
                        height += stairsize; // jff 6/28/98 change demo compatibility

                    // if sector's floor already moving, look for another
                    if (floorActive(tsec)) //jff 2/22/98
                        continue;

                    /* cph - see comment above - do this iff we didn't do so above */
                    if (!m_game->m_comp[comp_stairs] && m_game->m_compLevel != mbf_compatibility)
                        height += stairsize;

                    sec = tsec;
                    oldsecnum = newsecnum;

                    // create and initialize a thinker for the next step
                    auto floor = std::make_shared<Floor>(m_game);
                    addThinker(floor);

                    sec->m_floordata = floor.get(); //jff 2/22/98
                    floor->direction = 1;
                    floor->sector = sec;
                    floor->speed = speed;
                    floor->floordestheight = height;
                    floor->type = buildStair; //jff 3/31/98 do not leave uninited
                    floor->crush = crush; //jff 2/27/98 fix uninitialized crush field

                    ok = 1;
                    break;
                }
            } while (ok); // continue until no next step is found
        }
        /* killough 10/98: compatibility option */
        if (m_game->m_comp[comp_stairs]) {
            auto& secList = m_game->m_map.getSectorsForTag(line->special_args[0]);

            /* cph 2001/09/22 - emulate buggy MBF comp_stairs for demos, with logic
        * reversed since we now have a separate outer loop index.
        * DEMOSYNC - what about boom_compatibility_compatibility?
        */
            if (m_game->m_compLevel >= mbf_compatibility && m_game->m_compLevel < prboom_3_compatibility) {
                // Trash outer loop index
                for (size_t i = 0; i < secList.size(); i++) {
                    if (secList[i]->m_sectorIndex == oldsecnum || i + 1 >= secList.size())
                        break;
                }
            } else {
                /* cph 2001/09/22 - now the correct comp_stairs - Doom used a linear
            * search from the last secnum, so we set that as a minimum value and do
            * a fresh tag search
            */
                for (size_t i = 0; i < secList.size(); i++)
                    if (i + 1 >= secList.size() || secList[i]->m_sectorIndex > oldsecnum)
                        break;
            }
        }
    }
    return rtn;
}

int PlayManager::doElevator(Linedef* line, ElevatorType type) {
    int rtn = 0;
    // act on all sectors with the same tag as the triggering linedef
    for (Sector* sec : m_game->m_map.getSectorsForTag(line->special_args[0])) {
        // If either floor or ceiling is already activated, skip it
        if (sec->m_floordata || sec->m_ceilingdata) //jff 2/22/98
            continue;

        rtn = 1;
        spawnElevator(sec, line, type, ELEVATORSPEED, 0);
    }
    return rtn;
}

void PlayManager::spawnElevator(Sector* sec, Linedef* line, ElevatorType type, Fixed speed, Fixed height) {
    auto elevator = std::make_shared<Elevator>(m_game);
    addThinker(elevator);
    sec->m_floordata = elevator.get(); //jff 2/22/98
    sec->m_ceilingdata = elevator.get(); //jff 2/22/98
    elevator->type = type;
    elevator->speed = speed;
    elevator->sector = sec;

    switch (type) {
    case elevateDown:
        elevator->direction = -1;
        elevator->floordestheight = findNextLowestFloor(sec, sec->floorheight);
        elevator->ceilingdestheight = sec->ceilingheight + elevator->floordestheight - sec->floorheight;
        break;
    case elevateUp:
        elevator->direction = 1;
        elevator->floordestheight = findNextHighestFloor(sec, sec->floorheight);
        elevator->ceilingdestheight = sec->ceilingheight + elevator->floordestheight - sec->floorheight;
        break;
    case elevateCurrent:
        elevator->floordestheight = line->frontsector->floorheight;
        elevator->ceilingdestheight = sec->ceilingheight + elevator->floordestheight - sec->floorheight;
        elevator->direction = elevator->floordestheight > sec->floorheight ? 1 : -1;
        break;
    case elevateRaise:
        elevator->direction = 1;
        elevator->floordestheight = sec->floorheight + height;
        elevator->ceilingdestheight = sec->ceilingheight + height;
        break;
    case elevateLower:
        elevator->direction = -1;
        elevator->floordestheight = sec->floorheight - height;
        elevator->ceilingdestheight = sec->ceilingheight - height;
        break;
    }
}

int PlayManager::spawnDonut(Sector* s1, Linedef* line, Fixed pillarspeed, Fixed slimespeed) {
    // do not start the donut if the pillar is already moving
    if (floorActive(s1))
        return 0;

    int rtn = 0;

    // heretic_note: rtn = 1; // probably doesn't matter?

    Sector* s2 = getNextSector(s1->m_lines[0], s1); // s2 is pool's sector

    // note lowest numbered line around
    // pillar must be two-sided
    if (!s2) {
        if (m_game->hasDemoCompatibility()) {
            // lprintf(LO_ERROR,
            //         "DoDonut: lowest numbered line (linedef: %d) "
            //         "around pillar (sector: %d) must be two-sided. "
            //         "Unexpected behavior may occur in Vanilla Doom.\n",
            //         s1->lines[0]->iLineID,
            //         s1->iSectorID);
            return 0;
        } else {
            return 0;
        }
    }

    /* do not start the donut if the pool is already moving
   * cph - DEMOSYNC - was !compatibility */
    if (m_game->m_comp[comp_floors] && floorActive(s2))
        return 0;

    // find a two sided line around the pool whose other side isn't the pillar
    for (size_t i = 0; i < s2->m_lines.size(); i++) {
        //jff 3/29/98 use true two-sidedness, not the flag
        // killough 4/5/98: changed demo_compatibility to compatibility
        if (m_game->m_comp[comp_model]) {
            // original code:   !s2->lines[i]->flags & ML_TWOSIDED
            // equivalent to:   (!s2->lines[i]->flags) & ML_TWOSIDED , i.e. 0
            // should be:       !(s2->lines[i]->flags & ML_TWOSIDED)
            if (((!s2->m_lines[i]->flags) & ML_TWOSIDED) || (s2->m_lines[i]->backsector == s1))
                continue;
        } else if (!s2->m_lines[i]->backsector || s2->m_lines[i]->backsector == s1)
            continue;

        rtn = 1; //jff 1/26/98 no donut action - no switch change on return

        Sector* s3 = s2->m_lines[i]->backsector; // s3 is model sector for changes

        Fixed s3_floorheight;
        LumpTexture s3_floorpic;

        if (!s3) {
            // e6y
            // s3->floorheight is an int at 0000:0000
            // s3->floorpic is a short at 0000:0008
            // Trying to emulate
            // lprintf(LO_ERROR,
            //         "doDonut: Access violation at linedef %d, sector %d. "
            //         "Unexpected behavior may occur in Vanilla Doom.\n",
            //         line->iLineID,
            //         s1->iSectorID);
            // if (DonutOverrun(&s3_floorheight, &s3_floorpic)) {
            //     lprintf(LO_WARN,
            //             "doDonut: Emulated with floorheight %d, floor pic %d.\n",
            //             s3_floorheight >> 16,
            //             s3_floorpic);
            // } else {
            //     lprintf(LO_WARN, "doDonut: Not emulated.\n");
            break;
            // } TODO overrun
        } else {
            s3_floorheight = s3->floorheight;
            s3_floorpic = s3->floorpic;
        }

        //  Spawn rising slime
        auto floor = std::make_shared<Floor>(m_game);
        addThinker(floor);
        s2->m_floordata = floor.get(); //jff 2/22/98
        floor->type = donutRaise;
        floor->crush = NO_CRUSH;
        floor->direction = 1;
        floor->sector = s2;
        floor->speed = slimespeed;
        floor->texture = s3_floorpic;
        floor->floordestheight = s3_floorheight;

        //  Spawn lowering donut-hole pillar
        floor = std::make_shared<Floor>(m_game);
        addThinker(floor);
        s1->m_floordata = floor.get(); //jff 2/22/98
        floor->type = lowerFloor;
        floor->crush = NO_CRUSH;
        floor->direction = -1;
        floor->sector = s1;
        floor->speed = pillarspeed;
        floor->floordestheight = s3_floorheight;
        break;
    }

    return rtn;
}

int PlayManager::doDonut(Linedef* line) {
    int rtn = 0;
    for (Sector* sec : m_game->m_map.getSectorsForTag(line->special_args[0])) {
        rtn |= spawnDonut(sec, line, FLOORSPEED / 2, FLOORSPEED / 2);
    }
    return rtn;
}

int PlayManager::doGenStairs(Linedef* line) {
    unsigned value = (unsigned)line->special - GenStairsBase;

    // parse the bit fields in the line's special type

    int Igno = (value & StairIgnore) >> StairIgnoreShift;
    int Dirn = (value & StairDirection) >> StairDirectionShift;
    int Step = (value & StairStep) >> StairStepShift;
    int Sped = (value & StairSpeed) >> StairSpeedShift;
    int Trig = (value & TriggerType) >> TriggerTypeShift;

    int rtn = 0;

    if ((Trig == PushOnce || Trig == PushMany) && !(line->backsector)) {
        return rtn;
    }

    for (Sector* sec : findGenLinSectors((TriggerKind)Trig, line)) {
        //Do not start another function if floor already moving
        //jff 2/26/98 add special lockout condition to wait for entire
        //staircase to build before retriggering
        if (floorActive(sec) || sec->stairlock)
            continue;

        // new floor thinker
        rtn = 1;
        auto floor = std::make_shared<Floor>(m_game);
        addThinker(floor);
        sec->m_floordata = floor.get();
        floor->direction = Dirn ? 1 : -1;
        floor->sector = sec;

        // setup speed of stair building
        switch (Sped) {
        default:
        case SpeedSlow:
            floor->speed = FLOORSPEED / 4;
            break;
        case SpeedNormal:
            floor->speed = FLOORSPEED / 2;
            break;
        case SpeedFast:
            floor->speed = FLOORSPEED * 2;
            break;
        case SpeedTurbo:
            floor->speed = FLOORSPEED * 4;
            break;
        }

        Fixed stairsize;

        // setup stepsize for stairs
        switch (Step) {
        default:
        case 0:
            stairsize = 4 * FRACUNIT;
            break;
        case 1:
            stairsize = 8 * FRACUNIT;
            break;
        case 2:
            stairsize = 16 * FRACUNIT;
            break;
        case 3:
            stairsize = 24 * FRACUNIT;
            break;
        }

        Fixed speed = floor->speed;
        Fixed height = sec->floorheight + floor->direction * stairsize;
        floor->floordestheight = height;
        LumpTexture texture = sec->floorpic;
        floor->crush = NO_CRUSH;
        floor->type = genBuildStair; // jff 3/31/98 do not leave uninited

        sec->stairlock = -2; // jff 2/26/98 set up lock on current sector
        sec->nextsec = -1;
        sec->prevsec = -1;

        int oldsecnum = sec->m_sectorIndex;
        // Find next sector to raise
        // 1.     Find 2-sided line with same sector side[0]
        // 2.     Other side is the next sector to raise
        do {
            int ok = 0;
            for (size_t i = 0; i < sec->m_lines.size(); i++) {
                if (!((sec->m_lines[i])->backsector))
                    continue;

                Sector* tsec = (sec->m_lines[i])->frontsector;
                int newsecnum = tsec->m_sectorIndex;

                if (oldsecnum != newsecnum)
                    continue;

                tsec = (sec->m_lines[i])->backsector;
                newsecnum = tsec->m_sectorIndex;

                if (!Igno && tsec->floorpic.m_name != texture.m_name)
                    continue;

                /* jff 6/19/98 prevent double stepsize */
                if (m_game->m_compLevel < boom_202_compatibility)
                    height += floor->direction * stairsize;

                //jff 2/26/98 special lockout condition for retriggering
                if (floorActive(tsec) || tsec->stairlock)
                    continue;

                /* jff 6/19/98 increase height AFTER continue */
                if (m_game->m_compLevel >= boom_202_compatibility)
                    height += floor->direction * stairsize;

                // jff 2/26/98
                // link the stair chain in both directions
                // lock the stair sector until building complete
                sec->nextsec = newsecnum; // link step to next
                tsec->prevsec = oldsecnum; // link next back
                tsec->nextsec = -1; // set next forward link as end
                tsec->stairlock = -2; // lock the step

                sec = tsec;
                oldsecnum = newsecnum;
                floor = std::make_shared<Floor>(m_game);

                addThinker(floor);

                sec->m_floordata = floor.get();
                floor->direction = Dirn ? 1 : -1;
                floor->sector = sec;
                floor->speed = speed;
                floor->floordestheight = height;
                floor->crush = NO_CRUSH;
                floor->type = genBuildStair; // jff 3/31/98 do not leave uninited

                ok = 1;
                break;
            }
        } while (ok);
    }
    // retriggerable generalized stairs build up or down alternately
    if (rtn)
        line->special ^= StairDirection; // alternate dir on succ activations
    return rtn;
}

int PlayManager::doGenCrusher(Linedef* line) {
    unsigned value = (unsigned)line->special - GenCrusherBase;

    // parse the bit fields in the line's special type

    int Slnt = (value & CrusherSilent) >> CrusherSilentShift;
    int Sped = (value & CrusherSpeed) >> CrusherSpeedShift;
    int Trig = (value & TriggerType) >> TriggerTypeShift;

    //jff 2/22/98  Reactivate in-stasis ceilings...for certain types.
    //jff 4/5/98 return if activated
    int rtn = 0;

    if ((Trig == PushOnce || Trig == PushMany) && !(line->backsector)) {
        return rtn;
    }

    for (Sector* sec : findGenLinSectors((TriggerKind)Trig, line)) {
        // Do not start another function if ceiling already moving
        if (ceilingActive(sec)) //jff 2/22/98
            continue;

        // new ceiling thinker
        rtn = 1;
        auto ceiling = std::make_shared<Ceiling>(m_game);
        addThinker(ceiling);
        sec->m_ceilingdata = ceiling.get(); //jff 2/22/98
        ceiling->crush = DOOM_CRUSH;
        ceiling->direction = -1;
        ceiling->sector = sec;
        ceiling->texture = sec->ceilingpic;
        ceiling->newspecial.copySpecial(*sec);
        ceiling->tag = sec->tag;
        ceiling->type = Slnt ? genSilentCrusher : genCrusher;
        ceiling->silent = (ceiling->type == genSilentCrusher);
        ceiling->topheight = sec->ceilingheight;
        ceiling->bottomheight = sec->floorheight + (8 * FRACUNIT);

        // setup ceiling motion speed
        switch (Sped) {
        case SpeedSlow:
            ceiling->speed = CEILSPEED;
            break;
        case SpeedNormal:
            ceiling->speed = CEILSPEED * 2;
            break;
        case SpeedFast:
            ceiling->speed = CEILSPEED * 4;
            break;
        case SpeedTurbo:
            ceiling->speed = CEILSPEED * 8;
            break;
        default:
            break;
        }
        ceiling->oldspeed = ceiling->speed;

        m_activeCeilings.push_back(ceiling.get()); // add to list of active ceilings
    }
    return rtn;
}

void PlayManager::addControlFloorScroller(Fixed dx, Fixed dy, int control, int affectee, int accel, int flags) {
    auto scroll = std::make_shared<ControlScroll>(m_game, ControlScroll::Floor);
    scroll->dx = dx;
    scroll->dy = dy;
    scroll->flags = flags;
    scroll->affectee = affectee;
    scroll->accel = accel;
    scroll->vdx = 0;
    scroll->vdy = 0;
    scroll->control = control;
    scroll->last_height = 0;

    if (scroll->control != -1)
        scroll->last_height =
            m_game->m_map.m_sectors[control].floorheight + m_game->m_map.m_sectors[control].ceilingheight;

    addThinker(scroll);
}

void PlayManager::addControlCeilingScroller(Fixed dx, Fixed dy, int control, int affectee, int accel, int flags) {
    auto scroll = std::make_shared<ControlScroll>(m_game, ControlScroll::Ceiling);
    scroll->dx = dx;
    scroll->dy = dy;
    scroll->flags = flags;
    scroll->affectee = affectee;
    scroll->accel = accel;
    scroll->vdx = 0;
    scroll->vdy = 0;
    scroll->control = control;
    scroll->last_height = 0;

    if (scroll->control != -1)
        scroll->last_height =
            m_game->m_map.m_sectors[control].floorheight + m_game->m_map.m_sectors[control].ceilingheight;

    addThinker(scroll);
}

void PlayManager::addControlFloorCarryScroller(Fixed dx, Fixed dy, int control, int affectee, int accel, int flags) {
    auto scroll = std::make_shared<ControlScroll>(m_game, ControlScroll::Carry);
    scroll->dx = dx;
    scroll->dy = dy;
    scroll->flags = flags;
    scroll->affectee = affectee;
    scroll->accel = accel;
    scroll->vdx = 0;
    scroll->vdy = 0;
    scroll->control = control;
    scroll->last_height = 0;

    if (scroll->control != -1)
        scroll->last_height =
            m_game->m_map.m_sectors[control].floorheight + m_game->m_map.m_sectors[control].ceilingheight;

    addThinker(scroll);
}

void PlayManager::buildMobjThingIDList() {
    for (auto& thinker : m_thinkers[th_all]) {
        if (auto mobj = dyn_cast<Mobj>(thinker)) {
            if (mobj->tid == 0)
                continue;
            m_thingIdMobjs[mobj->tid].push_back(mobj.get());
        }
    }
}

std::vector<Mobj*>& PlayManager::getMobjsFromThingId(short tid) {
    return m_thingIdMobjs.at(tid);
}

Mobj* PlayManager::teleportDestination(short tid, int tag) {
    if (tid) {
        int count = 0;
        Mobj* targett;

        for (Mobj* target : getMobjsFromThingId(tid)) {
            targett = target;
            if (target->isTeleportDestination()) {
                if (!tag || target->subsector->sector->tag == tag) {
                    ++count;
                }
            }
        }

        if (!count) {
            if (!tag) {
                // Fall back on map spots
                for (auto& target : getMobjsFromThingId(tid)) {
                    targett = target;
                    if (target->isMapSpot()) {
                        break;
                    }
                }

                // Fall back on any nonblocking thing
                if (!targett) {
                    for (Mobj* target : getMobjsFromThingId(tid)) {
                        targett = target;
                        if (!(target->flags & MF_SOLID)) {
                            break;
                        }
                    }
                }

                return targett;
            }
        } else {
            if (count > 1) {
                count = 1 + (m_game->m_rng.random(pr_hexen) % count);
            }

            for (Mobj* target : getMobjsFromThingId(tid)) {
                targett = target;
                if (target->isTeleportDestination()) {
                    if (!tag || target->subsector->sector->tag == tag) {
                        if (!--count) {
                            return target;
                        }
                    }
                }
            }
        }

        return nullptr;
    }

    for (Sector* sec : m_game->m_map.getSectorsForTag(tag)) {
        for (auto& th : m_thinkers[th_misc])
            if (auto m = dyn_cast<Mobj>(th)) {
                if (m->type == MT_TELEPORTMAN && m->subsector->sector->m_sectorIndex == sec->m_sectorIndex)
                    return m.get();
            }
    }
    return nullptr;
}

int PlayManager::teleportToDestination(Mobj* destination, Linedef* line, Mobj* thing, int flags) {
    Fixed oldx = thing->x;
    Fixed oldy = thing->y;
    Fixed oldz = thing->z;
    Fixed momx = thing->momx;
    Fixed momy = thing->momy;
    Fixed z = thing->z - thing->floorz;
    Player* player = thing->player;
    Angle angle = 0;
    Fixed c = 0, s = 0;

    // Get the angle between the exit thing and source linedef.
    // Rotate 90 degrees, so that walking perpendicularly across
    // teleporter linedef causes thing to exit in the direction
    // indicated by the exit thing.
    if (flags & (TELF_ROTATEBOOM | TELF_ROTATEBOOMINVERSE) && line) {
        angle = m_game->pointToAngle2(0, 0, line->dx, line->dy) - destination->angle + ANG90;

        if (flags & TELF_ROTATEBOOMINVERSE)
            angle = angle + ANG180;

        s = m_game->m_fineSine[angle >> ANGLETOFINESHIFT];
        c = m_game->m_fineCosine[angle >> ANGLETOFINESHIFT];
    }

    // killough 5/12/98: exclude voodoo dolls:
    if (player && m_game->getPlayerID(player) == -1)
        player = nullptr;

    if (!m_game->m_map.teleportMove(thing, destination->x, destination->y, false)) /* killough 8/9/98 */
        return 0;

    if (flags & (TELF_ROTATEBOOM | TELF_ROTATEBOOMINVERSE)) {
        if (line) {
            // Rotate thing according to difference in angles
            thing->angle.m_value += angle;

            // Rotate thing's momentum to come out of exit just like it entered
            thing->momx = Fixed::mul(momx, c) - Fixed::mul(momy, s);
            thing->momy = Fixed::mul(momy, c) + Fixed::mul(momx, s);
        }
    } else if (!(flags & TELF_KEEPORIENTATION)) {
        thing->angle = destination->angle;
    }

    if (destination->useTeleportDestinationHeight())
        thing->z = destination->z;
    else if (flags & TELF_KEEPHEIGHT)
        thing->z = thing->floorz + z;
    else if (m_game->m_compLevel != finaldoom_compatibility)
        thing->z = thing->floorz;
    thing->PrevZ = thing->z;

    if (flags & TELF_SOURCEFOG) {
        // spawn teleport fog and emit sound at source
        spawnMobj(oldx, oldy, oldz, MT_TFOG)->startSound(sfx_telept);
    }

    if (flags & TELF_DESTFOG) {
        // spawn teleport fog and emit sound at destination
        spawnMobj(destination->x + 20 * m_game->m_fineCosine[destination->angle >> ANGLETOFINESHIFT],
                  destination->y + 20 * m_game->m_fineSine[destination->angle >> ANGLETOFINESHIFT],
                  thing->z,
                  MT_TFOG)
            ->startSound(sfx_telept);
    }

    /* don't move for a bit
    * cph - DEMOSYNC - BOOM had (player) here? */
    if (auto thingPlayer = thing->player) {
        if (((flags & TELF_DESTFOG) || !(flags & TELF_KEEPORIENTATION)) && !(flags & TELF_KEEPVELOCITY))
            thing->reactiontime = 18;
    }

    if (!(flags & TELF_KEEPORIENTATION) && !(flags & TELF_KEEPVELOCITY)) {
        thing->momx = thing->momy = thing->momz = 0;

        /* killough 10/98: kill all bobbing momentum too */
        if (player)
            player->playerMomx = player->playerMomy = 0;
    }

    if (player) {
        // This code was different between silent and non-silent functions.
        if (flags & TELF_KEEPORIENTATION) {
            // Adjust player's view, in case there has been a height change
            if (player) {
                // Save the current deltaviewheight, used in stepping
                Fixed deltaviewheight = player->deltaviewheight;

                // Clear deltaviewheight, since we don't want any changes
                player->deltaviewheight = 0;

                // Set player's view according to the newly set parameters
                player->calcHeight();

                // Reset the delta to have the same dynamics as before
                player->deltaviewheight = deltaviewheight;
            }
        } else {
            player->viewz = thing->z + player->viewheight;
        }

        // e6y
        player->resetAfterTeleport();
    }

    return 1;
}

void PlayManager::updateSpecials() {
    if (!m_game->isHexen()) {
        // Downcount level timer, exit level if elapsed
        // if (levelTimer == true) {
        //     TODO levelTimeCount--;
        //     if (!levelTimeCount)
        //         G_ExitLevel(0);
        // }

        // // Check frag counters, if frag limit reached, exit level // Ty 03/18/98
        // //  Seems like the total frags should be kept in a simple
        // //  array somewhere, but until they are...
        // // TODO
        // if (levelFragLimit == true) // we used -frags so compare count
        // {
        //     int k, m, fragcount, exitflag = false;
        //     for (k = 0; k < g_maxplayers; k++) {
        //         if (!playeringame[k])
        //             continue;
        //         fragcount = 0;
        //         for (m = 0; m < g_maxplayers; m++) {
        //             if (!playeringame[m])
        //                 continue;
        //             fragcount += (m != k) ? players[k].frags[m] : -players[k].frags[m];
        //         }
        //         if (fragcount >= levelFragLimitCount)
        //             exitflag = true;
        //         if (exitflag == true)
        //             break; // skip out of the loop--we're done
        //     }
        //     if (exitflag == true)
        //         G_ExitLevel(0);
        // }
    }

    // TODO
    // // MAP_FORMAT_TODO: needs investigation
    // if (!map_format.animdefs) {
    //     // Animate flats and textures globally
    //     for (anim = anims; anim < lastanim; anim++) {
    //         for (i = 0; i < anim->numpics; ++i) {
    //             pic = anim->basepic + ((leveltime / anim->speed + i) % anim->numpics);
    //             if (anim->istexture)
    //                 texturetranslation[anim->basepic + i] = pic;
    //             else
    //                 flattranslation[anim->basepic + i] = pic;
    //         }
    //     }
    // }

    // Check buttons (retriggerable switches) and change texture on timeout
    for (size_t i = 0; i < MAXBUTTONS; i++) {
        if (m_buttonList[i].m_timer) {
            m_buttonList[i].m_timer--;
            if (!m_buttonList[i].m_timer) {
                Sidedef& side = m_game->m_map.m_sidedefs[m_buttonList[i].m_line->sidenum[0]];
                switch (m_buttonList[i].m_where) {
                case top:
                    side.toptexture = *m_buttonList[i].m_switchIdx;
                    break;

                case middle:
                    side.midtexture = *m_buttonList[i].m_switchIdx;
                    break;

                case bottom:
                    side.bottomtexture = *m_buttonList[i].m_switchIdx;
                    break;
                }
                m_game->m_dirtySidedefs.insert(&side);
                if (!m_game->isHexen()) {
                    /* don't take the address of the switch's sound origin,
           * unless in a compatibility mode. */
                    DegenMobj* so = m_buttonList[i].m_soundOrg;
                    if (m_game->m_comp[comp_sound] || m_game->m_compLevel < prboom_6_compatibility) {
                        static DegenMobj zero{};
                        /* since the m_buttonList array is usually zeroed out,
                        * button popouts generally appear to come from (0,0) */
                        so = &zero;
                    }

                    m_game->startLineSound(m_buttonList[i].m_line, so, m_game->m_sfxSwtchn);
                }
                m_buttonList.fill(Button{});
            }
        }
    }
}

int PlayManager::lightTurnOn(Linedef* line, int bright) {
    for (Sector* sector : m_game->m_map.getSectorsForTag(line->special_args[0])) {
        int tbright = bright; //jff 5/17/98 search for maximum PER sector

        // bright = 0 means to search for highest light level surrounding sector

        if (!bright) {
            Sector* temp;
            for (size_t j = 0; j < sector->m_lines.size(); j++) {
                if ((temp = getNextSector(sector->m_lines[j], sector)) && temp->lightlevel > tbright)
                    tbright = temp->lightlevel;
            }
        }

        sector->lightlevel = tbright;
        m_game->m_dirtyOtherSectors.insert(sector);

        //jff 5/17/98 unless compatibility optioned
        //then maximum near ANY tagged sector
        if (m_game->m_comp[comp_model])
            bright = tbright;
    }
    return 1;
}

void PlayManager::clearNonGeneralizedSectorSpecial(Sector* sector) {
    // jff 3/14/98 clear non-generalized sector type
    sector->special &= m_game->m_mapFormat->generalized_mask;
}

int PlayManager::findMinSurroundingLight(Sector* sector, int max) {
    int min = max;
    for (size_t i = 0; i < sector->m_lines.size(); i++) {
        Linedef* line = sector->m_lines[i];
        Sector* check = getNextSector(line, sector);

        if (!check)
            continue;

        if (check->lightlevel < min)
            min = check->lightlevel;
    }
    return min;
}

void PlayManager::spawnFireFlicker(Sector* sector) {
    clearNonGeneralizedSectorSpecial(sector);

    auto flick = std::make_shared<FireFlicker>(m_game);
    addThinker(flick);

    flick->sector = sector;
    sector->m_lightingdata = flick.get();
    flick->maxlight = sector->lightlevel;
    flick->minlight = findMinSurroundingLight(sector, sector->lightlevel) + 16;
    flick->count = 4;
}

void PlayManager::spawnLightFlash(Sector* sector) {
    clearNonGeneralizedSectorSpecial(sector);

    auto flash = std::make_shared<LightFlash>(m_game);
    addThinker(flash);

    flash->sector = sector;
    sector->m_lightingdata = flash.get();
    flash->maxlight = sector->lightlevel;

    flash->minlight = findMinSurroundingLight(sector, sector->lightlevel);
    flash->maxtime = 64;
    flash->mintime = 7;
    flash->count = (m_game->m_rng.random(pr_lights) & flash->maxtime) + 1;
}

void PlayManager::spawnStrobeFlash(Sector* sector, int fastOrSlow, int inSync) {
    auto flash = std::make_shared<Strobe>(m_game);
    addThinker(flash);

    flash->sector = sector;
    sector->m_lightingdata = flash.get();
    flash->darktime = fastOrSlow;
    flash->brighttime = STROBEBRIGHT;
    flash->maxlight = sector->lightlevel;
    flash->minlight = findMinSurroundingLight(sector, sector->lightlevel);

    if (flash->minlight == flash->maxlight)
        flash->minlight = 0;

    clearNonGeneralizedSectorSpecial(sector);

    if (!inSync)
        flash->count = (m_game->m_rng.random(pr_lights) & 7) + 1;
    else
        flash->count = 1;
}

void PlayManager::spawnGlowingLight(Sector* sector) {
    auto g = std::make_shared<Glow>(m_game);
    addThinker(g);

    g->sector = sector;
    sector->m_lightingdata = g.get();
    g->minlight = findMinSurroundingLight(sector, sector->lightlevel);
    g->maxlight = sector->lightlevel;
    g->direction = -1;

    clearNonGeneralizedSectorSpecial(sector);
}

int PlayManager::startLightStrobing(Linedef* line) {
    for (Sector* sec : m_game->m_map.getSectorsForTag(line->special_args[0])) {
        // Original code never stored lighting data,
        //   so this only stops a light appearing in old complevels,
        //   and only when there is a floor or ceiling thinker.
        if (m_game->hasDemoCompatibility() && planeActive(sec))
            continue;

        spawnStrobeFlash(sec, SLOWDARK, 0);
    }
    return 1;
}

int PlayManager::turnTagLightsOff(Linedef* line) {
    for (Sector* sector : m_game->m_map.getSectorsForTag(line->special_args[0])) {
        Sector* tsec;
        int min = sector->lightlevel;
        // find min neighbor light level
        for (size_t i = 0; i < sector->m_lines.size(); i++)
            if ((tsec = getNextSector(sector->m_lines[i], sector)) && tsec->lightlevel < min)
                min = tsec->lightlevel;
        sector->lightlevel = min;
        m_game->m_dirtyOtherSectors.insert(sector);
    }
    return 1;
}

int PlayManager::doChange(Linedef* line, TextureChange changetype, int tag) {
    int rtn = 0;
    for (Sector* sec : m_game->m_map.getSectorsForTag(tag)) {
        rtn = 1;
        // handle trigger or numeric change type
        switch (changetype) {
        case trigChangeOnly:
            if (line) {
                sec->floorpic = line->frontsector->floorpic;
                sec->copySpecial(*line->frontsector);
                m_game->m_dirtyOtherSectors.insert(sec);
            }
            break;
        case numChangeOnly: {
            Sector* secm = findModelFloorSector(sec->floorheight, sec);
            if (secm) { // if no model, no change
                sec->floorpic = secm->floorpic;
                sec->copySpecial(*secm);
                m_game->m_dirtyOtherSectors.insert(sec);
            }
            break;
        }
        default:
            break;
        }
    }
    return rtn;
}

void PlayManager::addSectorSecret(Sector* sector) {
    m_totalSecrets++;
    sector->flags |= SECF_SECRET | SECF_WASSECRET;
}

void PlayManager::addMobjSecret(Mobj* mobj) {
    m_totalSecrets++;
    mobj->flags2 |= MF2_COUNTSECRET;
}

void PlayManager::spawnDoorCloseIn30(Sector* sec) {
    auto door = std::make_shared<Door>(m_game);
    addThinker(door);
    sec->m_ceilingdata = door.get(); //jff 2/22/98
    sec->special = 0;
    door->sector = sec;
    door->direction = 0;
    door->type = m_game->m_doorNormal;
    door->speed = VDOORSPEED;
    door->topcountdown = 30 * 35;
    door->line = nullptr; // jff 1/31/98 remember line that triggered us
    door->lighttag = 0; /* killough 10/98: no lighting changes */
}

void PlayManager::spawnDoorRaiseIn5Mins(Sector* sec) {
    auto door = std::make_shared<Door>(m_game);
    addThinker(door);
    sec->m_ceilingdata = door.get(); //jff 2/22/98
    sec->special = 0;
    door->sector = sec;
    door->direction = 2;
    door->type = m_game->m_doorRaiseIn5Mins;
    door->speed = VDOORSPEED;
    door->topheight = findLowestCeilingSurrounding(sec);
    door->topheight -= 4 * FRACUNIT;
    door->topwait = VDOORWAIT;
    door->topcountdown = 5 * 60 * 35;
    door->line = nullptr; // jff 1/31/98 remember line that triggered us
    door->lighttag = 0; /* killough 10/98: no lighting changes */
}

//
// Silent linedef-based TELEPORTATION, by Lee Killough
// Primarily for rooms-over-rooms etc.
// This is the complete player-preserving kind of teleporter.
// It has advantages over the teleporter with thing exits.
//

// maximum fixed_t units to move object to avoid hiccups
#define FUDGEFACTOR 10

int PlayManager::silentLineTeleport(Linedef* line, int side, Mobj* thing, int tag, bool reverse) {
    if (side || thing->flags & MF_MISSILE)
        return 0;

    for (Linedef* l : m_game->m_map.getLinesForTag(tag))
        if (l->backsector) {
            // Get the thing's position along the source linedef
            Fixed pos = std::abs(line->dx) > std::abs(line->dy) ? Fixed::div(thing->x - line->v1->m_x, line->dx)
                                                                : Fixed::div(thing->y - line->v1->m_y, line->dy);

            // Get the angle between the two linedefs, for rotating
            // orientation and momentum. Rotate 180 degrees, and flip
            // the position across the exit linedef, if reversed.
            Angle angle = (reverse ? pos = FRACUNIT - pos, 0 : ANG180) + m_game->pointToAngle2(0, 0, l->dx, l->dy) -
                m_game->pointToAngle2(0, 0, line->dx, line->dy);

            // Interpolate position across the exit linedef
            Fixed x = l->v2->m_x - Fixed::mul(pos, l->dx);
            Fixed y = l->v2->m_y - Fixed::mul(pos, l->dy);

            // Sine, cosine of angle adjustment
            Fixed s = m_game->m_fineSine[angle >> ANGLETOFINESHIFT];
            Fixed c = m_game->m_fineCosine[angle >> ANGLETOFINESHIFT];

            // Maximum distance thing can be moved away from interpolated
            // exit, to ensure that it is on the correct side of exit linedef
            int fudge = FUDGEFACTOR;

            // Whether this is a player, and if so, a pointer to its player_t.
            // Voodoo dolls are excluded by making sure thing->player->mo==thing.
            Player* player = nullptr;
            if (auto p = thing->player) {
                player = m_game->getPlayerID(p) != -1 ? p : nullptr;
            }

            // Whether walking towards first side of exit linedef steps down
            int stepdown = l->frontsector->floorheight < l->backsector->floorheight;

            // Height of thing above ground
            Fixed z = thing->z - thing->floorz;

            // Side to exit the linedef on positionally.
            //
            // Notes:
            //
            // This flag concerns exit position, not momentum. Due to
            // roundoff error, the thing can land on either the left or
            // the right side of the exit linedef, and steps must be
            // taken to make sure it does not end up on the wrong side.
            //
            // Exit momentum is always towards side 1 in a reversed
            // teleporter, and always towards side 0 otherwise.
            //
            // Exiting positionally on side 1 is always safe, as far
            // as avoiding oscillations and stuck-in-wall problems,
            // but may not be optimum for non-reversed teleporters.
            //
            // Exiting on side 0 can cause oscillations if momentum
            // is towards side 1, as it is with reversed teleporters.
            //
            // Exiting on side 1 slightly improves player viewing
            // when going down a step on a non-reversed teleporter.

            int side = reverse || (player && stepdown);

            // Make sure we are on correct side of exit linedef.
            while (m_game->m_mapFormat->pointOnLineSide(x, y, *l) != side && --fudge >= 0)
                if (std::abs(l->dx) > std::abs(l->dy))
                    y -= (l->dx < 0) != side ? -1 : 1;
                else
                    x += (l->dy < 0) != side ? -1 : 1;

            // Attempt to teleport, aborting if blocked
            if (!m_game->m_map.teleportMove(thing, x, y, false)) /* killough 8/9/98 */
                return 0;

            // e6y
            if (player && player == thing)
                player->resetAfterTeleport();

            // Adjust z position to be same height above ground as before.
            // Ground level at the exit is measured as the higher of the
            // two floor heights at the exit linedef.
            thing->z = z + m_game->m_map.m_sidedefs[l->sidenum[stepdown]].sector->floorheight;
            thing->PrevZ = thing->z;

            // Rotate thing's orientation according to difference in linedef angles
            thing->angle.m_value += angle;

            // Momentum of thing crossing teleporter linedef
            x = thing->momx;
            y = thing->momy;

            // Rotate thing's momentum to come out of exit just like it entered
            thing->momx = Fixed::mul(x, c) - Fixed::mul(y, s);
            thing->momy = Fixed::mul(y, c) + Fixed::mul(x, s);

            // Adjust a player's view, in case there has been a height change
            if (player) {
                // Save the current deltaviewheight, used in stepping
                Fixed deltaviewheight = player->deltaviewheight;

                // Clear deltaviewheight, since we don't want any changes now
                player->deltaviewheight = 0;

                // Set player's view according to the newly set parameters
                player->calcHeight();

                // Reset the delta to have the same dynamics as before
                player->deltaviewheight = deltaviewheight;
            }

            // e6y
            if (player && player == thing)
                player->resetAfterTeleport();

            return 1;
        }
    return 0;
}

void PlayManager::addSideScroller(Fixed dx, Fixed dy, int affectee, int flags) {
    auto scroll = std::make_shared<Scroll>(m_game, Scroll::Side);
    scroll->dx = dx;
    scroll->dy = dy;
    scroll->flags = flags;
    scroll->affectee = affectee;
    addThinker(scroll);
}

void PlayManager::addControlSideScroller(Fixed dx, Fixed dy, int control, int affectee, int accel, int flags) {
    auto scroll = std::make_shared<ControlScroll>(m_game, ControlScroll::Side);
    scroll->dx = dx;
    scroll->dy = dy;
    scroll->flags = flags;
    scroll->affectee = affectee;
    scroll->accel = accel;
    scroll->vdx = 0;
    scroll->vdy = 0;
    scroll->control = control;
    scroll->last_height = 0;

    if (scroll->control != -1)
        scroll->last_height =
            m_game->m_map.m_sectors[control].floorheight + m_game->m_map.m_sectors[control].ceilingheight;

    addThinker(scroll);
}

void PlayManager::addWallScroller(Fixed dx, Fixed dy, const Linedef* l, int control, int accel) {
    Fixed x = std::abs(l->dx);
    Fixed y = std::abs(l->dy);
    Fixed d;

    if (y > x)
        d = x, x = y, y = d;

    d = Fixed::div(x,
                   m_game->m_fineSine[(m_game->m_tanToAngle[Fixed::div(y, x) >> DBITS] + ANG90) >> ANGLETOFINESHIFT]);

    // CPhipps - Import scroller calc overflow fix, compatibility optioned
    if (m_game->m_compLevel >= lxdoom_1_compatibility) {
        x = (Fixed)(((int64_t)dy * -l->dy - (int64_t)dx * l->dx) / d);
        y = (Fixed)(((int64_t)dy * l->dx - (int64_t)dx * l->dy) / d);
    } else {
        x = -Fixed::div(Fixed::mul(dy, l->dy) + Fixed::mul(dx, l->dx), d);
        y = -Fixed::div(Fixed::mul(dx, l->dy) - Fixed::mul(dy, l->dx), d);
    }

    addControlSideScroller(x, y, control, l->sidenum[0], accel, 0);
}

int PlayManager::lightTurnOnPartway(Linedef* line, Fixed level) {
    if (level < 0) // clip at extremes
        level = 0;
    if (level > FRACUNIT)
        level = FRACUNIT;

    // search all sectors for ones with same tag as activating line
    for (Sector* sector : m_game->m_map.getSectorsForTag(line->special_args[0])) {
        Sector* temp;
        int j, bright = 0, min = sector->lightlevel;

        for (j = 0; j < sector->m_lines.size(); j++)
            if ((temp = getNextSector(sector->m_lines[j], sector))) {
                if (temp->lightlevel > bright)
                    bright = temp->lightlevel;
                if (temp->lightlevel < min)
                    min = temp->lightlevel;
            }

        sector->lightlevel = // Set level in-between extremes
            (level * bright + (FRACUNIT - level) * min) >> FRACBITS;
        m_game->m_dirtyOtherSectors.insert(sector);
    }
    return 1;
}

}