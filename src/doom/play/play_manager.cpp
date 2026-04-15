#include "play_manager.hpp"
#include "doom/game.hpp"

void PlayManager::tick() {
    runThinkers();
    m_levelTime++;
}

void PlayManager::runThinkers() {
    for(auto& thinker : m_thinkers) {
        if(thinker->isMarkedForDeletion()) continue;
        thinker->think();
    }

    cleanThinkers();
}

void PlayManager::cleanThinkers() {
    std::erase_if(m_thinkers, [](auto& t){ return t->isMarkedForDeletion(); });
}


std::shared_ptr<Mobj> PlayManager::spawnMobj(Fixed x, Fixed y, Fixed z, MobjType type) {
    MobjInfo* info = &m_game.m_mobjInfo[type];
    std::shared_ptr<Mobj> mobj = std::make_shared<Mobj>(m_game);

    mobj->type = type;
    mobj->info = info;
    mobj->x = x;
    mobj->y = y;
    mobj->radius = info->m_radius;
    mobj->height = info->m_height;                                      // phares
    mobj->flags  = info->m_flags;
    mobj->flags2 = info->m_flags2;
    // if (raven) mobj->damage = info->m_damage;

    /* killough 8/23/98: no friends, bouncers, or touchy things in old demos */
    // if (!mbf_features)
    //     mobj->flags &= ~(MF_BOUNCES | MF_FRIEND | MF_TOUCHY);
    // else
    //     if (type == g_mt_player)         // Except in old demos, players
    //     mobj->flags |= MF_FRIEND;    // are always friends.

    // if (map_info.flags & MI_PASSOVER && mobj->flags & MF_SOLID)
    //     mobj->flags2 |= MF2_PASSMOBJ;

    mobj->health = mobj->getSpawnHealth();

    if (!(m_game.m_skillInfo.flags & SI_INSTANT_REACTION))
        mobj->reactiontime = info->m_reactiontime;

    if (type != ZMT_AMBIENTSOUND)
        mobj->lastlook = P_Random (pr_lastlook) % g_maxplayers;

    // do not set the state with P_SetMobjState,
    // because action routines can not be called yet

    st = &states[info->spawnstate];

    mobj->state  = st;
    mobj->tics   = st->tics;
    mobj->sprite = st->sprite;
    mobj->frame  = st->frame;
    mobj->touching_sectorlist = NULL; // NULL head of sector list // phares 3/13/98

    // set subsector and/or block links

    P_SetThingPosition (mobj);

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
    else if (raven && z == FLOATRANDZ)
    {
        fixed_t space;

        space = ((mobj->ceilingz) - (mobj->height)) - mobj->floorz;
        if (space > 48 * FRACUNIT)
        {
        space -= 40 * FRACUNIT;
        mobj->z =
            ((space * P_Random(pr_heretic)) >> 8) + mobj->floorz + 40 * FRACUNIT;
        }
        else
        {
        mobj->z = mobj->floorz;
        }
    }
    else if (hexen && mobj->flags2 & MF2_FLOATBOB)
    {
        mobj->z = mobj->floorz + z;     // artifact z passed in as height
    }
    else
    {
        mobj->z = z;
    }

    if (hexen)
    {
        if (mobj->flags2 & MF2_FOOTCLIP
            && P_GetThingFloorType(mobj) >= FLOOR_LIQUID
            && mobj->z == mobj->subsector->sector->floorheight)
        {
        mobj->floorclip = 10 * FRACUNIT;
        }
        else
        {
        mobj->floorclip = 0;
        }
    }
    else
    {
        if (mobj->flags2 & MF2_FOOTCLIP
            && P_GetThingFloorType(mobj) != FLOOR_SOLID
            && mobj->floorz == mobj->subsector->sector->floorheight)
        {
            mobj->flags2 |= MF2_FEETARECLIPPED;
        }
        else
        {
            mobj->flags2 &= ~MF2_FEETARECLIPPED;
        }
    }

    mobj->PrevX = mobj->x;
    mobj->PrevY = mobj->y;
    mobj->PrevZ = mobj->z;

    mobj->thinker.function = P_MobjThinker;

    //e6y
    mobj->friction = ORIG_FRICTION;                        // phares 3/17/98
    mobj->gravity = map_info.gravity;
    mobj->alpha = 1.f;
    mobj->index = -1;

    mobj->target = mobj->tracer = mobj->lastenemy = NULL;
    P_AddThinker(&mobj->thinker);
    if (!((mobj->flags ^ MF_COUNTKILL) & (MF_FRIEND | MF_COUNTKILL)))
        totallive++;

    m_thinkers.push_back(mobj);
    m_game.m_map.m_mobjList.push_back(mobj);
    return mobj;
}