#include "play_manager.hpp"
#include "cast.hpp"
#include "doom/game.hpp"
#include "doom/map_types.hpp"
#include "doom/play/thinker.hpp"
#include "doom/type.hpp"

#include <memory>

namespace doom {

void PlayManager::tick() {
    for(auto& pinfo : m_game->m_playerInfo) {
        if(!pinfo.m_player || !pinfo.m_inGame) continue;
        pinfo.m_player->playerThink();
    }

    runThinkers();
    m_levelTime++;
}

void PlayManager::runThinkers() {
    for(auto& thinker : m_thinkers[th_all]) {
        if(thinker->isMarkedForDeletion()) {
            std::erase(m_thinkers[thinker->getClass()], thinker);
            continue;
        }
        thinker->think();
    }

    cleanThinkers();
}

void PlayManager::cleanThinkers() {
    std::erase_if(m_thinkers[th_all], [](auto& t){ return t->isMarkedForDeletion(); });
}

void PlayManager::addThinker(std::shared_ptr<Thinker> thinker) {
    m_thinkers[th_all].push_back(thinker);
    updateThinkerClass(thinker);
}

void PlayManager::updateThinkerClass(std::shared_ptr<Thinker> thinker) {
    ThinkerClass tclass = th_misc;
    if(thinker->isMarkedForDeletion()) tclass = th_delete;
    else if(auto mobj = dyn_cast<Mobj>(thinker); mobj && mobj->health > 0 && mobj->flags & MF_COUNTKILL || mobj->type == MT_SKULL) {
        tclass = mobj->flags & MF_FRIEND ? th_friends : th_enemies;
    } 

    if(thinker->getClass() != th_null) {
        std::erase(m_thinkers[thinker->getClass()], thinker);
    }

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
    mobj->height = info->m_height;                                      // phares
    mobj->flags  = info->m_flags;
    mobj->flags2 = info->m_flags2;
    if (m_game->isRaven()) mobj->damage = info->m_damage;

    /* killough 8/23/98: no friends, bouncers, or touchy things in old demos */
    if (!m_game->hasMBFFeatures())
        mobj->flags &= ~(MF_BOUNCES | MF_FRIEND | MF_TOUCHY);
    else if (type == m_game->m_mtPlayer) {         // Except in old demos, players
        mobj->flags |= MF_FRIEND;    // are always friends.
    }

    // if (map_info.flags & MI_PASSOVER && mobj->flags & MF_SOLID)
    //     mobj->flags2 |= MF2_PASSMOBJ;

    mobj->health = mobj->getSpawnHealth();

    if (!(m_game->m_skillInfo.flags & SI_INSTANT_REACTION))
        mobj->reactiontime = info->m_reactiontime;

    if (type != m_game->m_zmtAmbientSound)
        mobj->lastlook = m_game->m_rng.random(pr_lastlook) % m_game->m_maxPlayers;

    // do not set the state with P_SetMobjState,
    // because action routines can not be called yet

    State* st = &m_game->m_states[info->m_spawnstate];

    mobj->state  = st;
    mobj->tics   = st->m_tics;
    mobj->spritenum = st->m_sprite;
    mobj->frame  = st->m_frame;

    // set subsector and/or block links

    // P_SetThingPosition (mobj);
    mobj->linkFromPosition();

    mobj->dropoffz =           /* killough 11/98: for tracking dropoffs */
    mobj->floorz   = mobj->subsector->sector->floorheight;
    mobj->ceilingz = mobj->subsector->sector->ceilingheight;

    if (z == ONFLOORZ)
    {
        mobj->z = mobj->floorz;
    }
    else if (z == ONCEILINGZ)
    {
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
    else
    {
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
    mobj->friction = ORIG_FRICTION;                        // phares 3/17/98
    // mobj->gravity = map_info.gravity;
    mobj->gravity = FRACUNIT; // dsda_LegacyGravity
    mobj->alpha = 1.f;
    mobj->index = -1;

    mobj->target = mobj->tracer = mobj->lastenemy = NULL;
    addThinker(mobj);
    if (!((mobj->flags ^ MF_COUNTKILL) & (MF_FRIEND | MF_COUNTKILL))) {
        m_game->m_totalLive++;
    }
}

static int typeToPlayer(short type) {
    if (type <= 4 && type > 0) return type - 1;
    // if (map_format.hexen && type >= 9100 && type <= 9103) return 4 + type - 9100;
    return -1;
}

bool PlayManager::isTypeMatch(unsigned doomednum, int type) {
    return (unsigned) m_game->m_mobjInfo[type].m_doomednum == doomednum &&
            m_game->m_mobjInfo[type].m_visibility & m_game->m_mapFormat->visibility;
}

MobjType PlayManager::findDoomedNum(short type) {
    struct Hash { int first, next; };
    static std::vector<Hash> hash;

    if (hash.empty())
    {
        hash.resize(m_game->m_mobjInfo.size());

        for (size_t i = 0; i < m_game->m_mobjInfo.size(); i++) {
            hash[i].first = m_game->m_mobjInfo.size();
        }

        for (size_t i = m_game->m_mobjTypeZero; i < m_game->m_mobjInfo.size(); i++) {
            if (m_game->m_mobjInfo[i].m_doomednum != -1)
            {
                unsigned h = (unsigned) m_game->m_mobjInfo[i].m_doomednum % m_game->m_mobjInfo.size();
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

    bool spawnMulti = m_game->m_skillInfo.flags & SI_SPAWN_MULTI;

    if (m_game->m_mapFormat->hexen) {
        // Check current game type with spawn flags
        if (m_game->m_netGame == false) {
            spawnMask = MTF_GSINGLE;
            if (spawnMulti) spawnMask |= MTF_GCOOP;
        }
        else if (m_game->m_deathmatch) {
            spawnMask = MTF_GDEATHMATCH;
        }
        else {
            spawnMask = MTF_GCOOP;
        }

        if (!(options & spawnMask)) return false;
    }
    else {
        /* jff "not single" thing flag */
        if (!spawnMulti && !m_game->m_netGame && options & MTF_NOTSINGLE) return false;

        //jff 3/30/98 implement "not deathmatch" thing flag
        if (m_game->m_netGame && m_game->m_deathmatch && options & MTF_NOTDM) return false;

        //jff 3/30/98 implement "not cooperative" thing flag
        if ((spawnMulti || m_game->m_netGame) && !m_game->m_deathmatch && options & MTF_NOTCOOP) return false;
    }

    // check for appropriate skill level
    if (
        m_game->m_skillInfo.spawn_filter == 1 ? !(options & MTF_SKILL1) :
        m_game->m_skillInfo.spawn_filter == 2 ? !(options & MTF_SKILL2) :
        m_game->m_skillInfo.spawn_filter == 3 ? !(options & MTF_SKILL3) :
        m_game->m_skillInfo.spawn_filter == 4 ? !(options & MTF_SKILL4) :
                                    !(options & MTF_SKILL5)
    ) {
        return false;
    }

    if (m_game->isHexen()) {
        static unsigned int classFlags[] = {
            0, // null class
            MTF_FIGHTER,
            MTF_CLERIC,
            MTF_MAGE
        };

        // Check current character classes with spawn flags
        if (m_game->m_netGame == false) {                           
            // Single player
            if ((options & classFlags[m_game->m_playerInfo[0].m_class]) == 0) {
                // Not for current class
                return false;
            }
        }
        else if (m_game->m_deathmatch == false) {                           
            // Cooperative
            spawnMask = 0;
            for (int i = 0; i < m_game->m_maxPlayers; i++)
            {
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
    return !m_game->m_deathmatch && (m_game->m_mapFormat->zdoom ?
                        // thing.special_args[0] == leave_data.position : TODO
                        true :
                        !thing.special_args[0]);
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

    if(shouldSpawnPlayer(thing)) {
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

    if(!m_game->m_playerInfo[player].m_inGame)
        return;

    /* cph 2001/08/14 - use the options field of memorised player starts to
    * indicate whether the start really exists in the level.
    */
    if (!mthing.options) {
        throw std::runtime_error("P_SpawnPlayer: attempt to spawn player at unavailable start point");
    }

    Fixed x    = mthing.x;
    Fixed y    = mthing.y;
    Fixed z    = ONFLOORZ;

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
        pptr = spawnMobj<Player>(x,y,z, m_game->m_mtPlayer);

    m_game->m_playerInfo[player].m_player = pptr.get();
    m_game->m_playerInfo[player].m_mo = pptr.get();

    m_game->playerReborn(player);

    // if (map_info.flags & MI_USE_PLAYER_START_Z)
    //     mobj->z += mthing->height;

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
        pptr->angle = ANG45 * (mthing.angle/45);

    // pptr->player     = p;
    // pptr->health     = p->health;
    pptr->prev_viewangle = pptr->angle;

    // pptr->mo            = mobj;
    pptr->viewheight    = m_game->m_viewHeight;

    // setup gun psprite

    pptr->setupPsprites();

    // give all cards in death match mode

    if (m_game->m_deathmatch)
    {
        for (size_t i = 0 ; i < NUMCARDS ; i++) {
            pptr->cards[i] = true;
        }
        if (pptr.get() == m_game->m_playerInfo[m_game->m_consolePlayer].m_player) {
            pptr->ravenkeys = 7;
        }
    }
    else if (pptr.get() == m_game->m_playerInfo[m_game->m_consolePlayer].m_player && !m_game->isHexen()) {
        pptr->ravenkeys = 0;
    }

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
        // S_StopSound(mobj);
        removeThinker(mobj);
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

    // if (sector_list) {
    //     P_DelSeclist(sector_list);
    //     sector_list = NULL;
    // }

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
        }
        else if (m_game->m_mobjInfo[type].m_flags2 & MF2_SPAWNFLOAT) {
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
            options & MTF_FRIEND &&
            m_game->hasMBFFeatures()) {
            mobj->flags |= MF_FRIEND;            // killough 10/98:
            updateThinkerClass(mobj);     // transfer friendliness flag

            // Friends can have a different spawn health
            mobj->health = mobj->getSpawnHealth();
        }

        if (mthing.health != FRACUNIT) {
            if (mthing.health < 0) mobj->health = -mthing.health >> FRACBITS;
            else mobj->health = Fixed::mul(mobj->health, mthing.health);
        }

        if (mthing.gravity != FRACUNIT) {
            if (mthing.gravity < 0) mobj->gravity = -mthing.gravity;
            // else mobj->gravity = Fixed::mul(map_info.gravity, mthing.gravity);
            else mobj->gravity = Fixed::mul(FRACUNIT, mthing.gravity); // dsda_LegacyGravity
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
            }
            else if (z == ONCEILINGZ) {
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
            if (m_game->isHexen()) mobj->special1.i = mthing.height;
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

        if (m_game->m_mapFormat->hexen)
        {
            if (mobj->flags & MF_COUNTKILL) {
                // Quantize angle to 45 degree increments
                mobj->angle = ANG45 * (mthing.angle / 45);
            }
            else {
                // Scale angle correctly (source is 0..359)
                mobj->angle = ((mthing.angle << 8) / 360) << 24;
            }
        }
        else {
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

    if (!m_game->isHexen())
    {
        switch(thingtype) {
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

    if (
        !m_game->m_mapFormat->hexen &&
        (
        m_game->hasDemoCompatibility() ||
        (
            m_game->m_compLevel >= lxdoom_1_compatibility &&
            options & MTF_RESERVED
        )
        )
    )
    {
        // if (!demo_compatibility) { // cph - Add warning about bad thing flags
        //     lprintf(LO_WARN, "P_SpawnMapThing: correcting bad flags (%u) (thing type %d)\n", options, thingtype);
        // }
        options &= MTF_SKILL1|MTF_SKILL2|MTF_SKILL3|MTF_SKILL4|MTF_SKILL5|MTF_AMBUSH|MTF_NOTSINGLE;
    }

    // count deathmatch start positions

    // doom2.exe has at most 10 deathmatch starts
    if (thingtype == 11) {
        if (m_game->hasCompatibility() && m_deathmatchStarts.size() >= 10) {
            return nullptr;
        }
        else {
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
        // if (map_info.flags & MI_FILTER_STARTS)
        // if (!P_ShouldSpawnMapThing(options))
        //     return NULL;

        // killough 7/19/98: Marine's best friend :)
        // if (
        // !netgame &&
        // player > 0 && player <= dogs &&
        // !players[player].secretcount
        // )
        // {  // use secretcount to avoid multiple dogs in case of multiple starts
        //     players[player].secretcount = 1;

        //     // killough 10/98: force it to be a friend
        //     options |= (map_format.zdoom ? MTF_FRIENDLY : MTF_FRIEND);
        //     if (HelperThing != -1) // haleyjd 9/22/99: deh substitution
        //     {
        //         int type = HelperThing - 1;
        //         if (type >= 0 && type < num_mobj_types)
        //         {
        //         i = type;
        //         }
        //         else
        //         {
        //         doom_printf("Invalid value %i for helper, ignored.", HelperThing);
        //         i = MT_DOGS;
        //         }
        //     }
        //     else {
        //         i = MT_DOGS;
        //     }
        //     goto spawnit;
        // }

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

    if (!m_game->isRaven() && thingtype >= 14001 && thingtype <= 14064)
    {
        idenNum = thingtype - 14000; // Ambient sound id
        thingtype = 14064; // ZMT_AMBIENTSOUND
    }

    if (!m_game->isRaven() && thingtype == 14065)
    {
        idenNum = mthing.special_args[0]; // Ambient sound id
        thingtype = 14064; // ZMT_AMBIENTSOUND
    }

    if (!m_game->isRaven() && thingtype >= 14100 && thingtype <= 14164)
    {
        idenNum = thingtype - 14100; // Mus change
        thingtype = 14164;            // MT_MUSICSOURCE
    }

    if (!m_game->isRaven() && thingtype == 14165 && m_game->m_mapFormat->hexen)
    {
        idenNum = between(0, 64, mthing.special_args[0]); // Mus change
        thingtype = 14164;            // MT_MUSICSOURCE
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
    z += (t - m_game->m_rng.random(pr_spawnblood))<<10;
    auto th = spawnMobj(x,y,z, MT_BLOOD);
    th->momz = FRACUNIT*2;
    th->tics -= m_game->m_rng.random(pr_spawnblood)&3;
    th->color = bleeder->info->m_bloodcolor;

    if (th->tics < 1) {
        th->tics = 1;
    }

    if (damage <= 12 && damage >= 9) {
        th->setState(S_BLOOD2);
    }
    else if (damage < 9) {
        th->setState(S_BLOOD3);
    }
}

void PlayManager::bloodSplatter(Fixed x, Fixed y, Fixed z, Mobj* originator) {
    auto mo = spawnMobj(x, y, z, m_game->m_mtBloodSplatter);
    mo->target = originator->ref();
    mo->momx = m_game->m_rng.subRandom() << m_game->m_bloodSplatterShift;
    mo->momy = m_game->m_rng.subRandom() << m_game->m_bloodSplatterShift;
    mo->momz = FRACUNIT * m_game->m_bloodSplatterWeight;
}

}