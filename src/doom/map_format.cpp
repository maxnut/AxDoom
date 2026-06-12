#include "map_format.hpp"
#include "doom/fixed.hpp"
#include "doom/info.hpp"
#include "doom/game.hpp"
#include "doom/play/ceiling.hpp"
#include "doom/play/door.hpp"
#include "doom/play/floor.hpp"
#include "doom/play/plat.hpp"
#include "doom/specials.hpp"

namespace doom {

DoomMapFormat::DoomMapFormat(Game* game)
    : MapFormat(game) {
    zdoom = false;
    hexen = false;
    polyobjs = false;
    acs = false;
    thing_id = false;
    sndseq = false;
    animdefs = false;
    doublesky = false;
    map99 = false;
    generalized_mask = ~31;
    switch_activation = 0; // not used
    // mapthing_size = sizeof(doom_mapthing_t);
    // maplinedef_size = sizeof(doom_maplinedef_t);
    mt_push = MT_PUSH;
    mt_pull = MT_PULL;
    dn_polyanchor = -1;
    dn_polyspawn_start = -1;
    dn_polyspawn_hurt = -1;
    dn_polyspawn_end = -1;
    visibility = VF_DOOM;
}

int MapFormat::boxOnLineSide(BoundingBox& bbox, const Linedef& ld) {
    switch (ld.slopetype) {
        int p;
    default: // shut up compiler warnings -- killough
    case ST_HORIZONTAL:
        return (bbox.m_box[BOXBOTTOM] > ld.v1->m_y) == (p = bbox.m_box[BOXTOP] > ld.v1->m_y) ? p ^ (ld.dx < 0) : -1;
    case ST_VERTICAL:
        return (bbox.m_box[BOXLEFT] < ld.v1->m_x) == (p = bbox.m_box[BOXRIGHT] < ld.v1->m_x) ? p ^ (ld.dy < 0) : -1;
    case ST_POSITIVE:
        return pointOnLineSide(bbox.m_box[BOXRIGHT], bbox.m_box[BOXBOTTOM], ld) ==
                (p = pointOnLineSide(bbox.m_box[BOXLEFT], bbox.m_box[BOXTOP], ld))
            ? p
            : -1;
    case ST_NEGATIVE:
        return (pointOnLineSide(bbox.m_box[BOXLEFT], bbox.m_box[BOXBOTTOM], ld)) ==
                (p = pointOnLineSide(bbox.m_box[BOXRIGHT], bbox.m_box[BOXTOP], ld))
            ? p
            : -1;
    }
}

int DoomMapFormat::pointOnSide(Fixed x, Fixed y, const Node& node) {
    if (!node.dx)
        return x <= node.x ? node.dy > 0 : node.dy < 0;

    if (!node.dy)
        return y <= node.y ? node.dx < 0 : node.dx > 0;

    x -= node.x;
    y -= node.y;

    // Try to quickly decide by looking at sign bits.
    if ((node.dy ^ node.dx ^ x ^ y) < 0)
        return (node.dy ^ x) < 0; // (left is negative)
    return Fixed::mul(y, node.dx >> FRACBITS) >= Fixed::mul(node.dy >> FRACBITS, x);
}

int DoomMapFormat::pointOnLineSide(Fixed x, Fixed y, const Linedef& line) {
    return !line.dx ? x <= line.v1->m_x ? line.dy > 0 : line.dy < 0
        : !line.dy
        ? y <= line.v1->m_y ? line.dx < 0 : line.dx > 0
        : Fixed::mul(y - line.v1->m_y, line.dx >> FRACBITS) >= Fixed::mul(line.dy >> FRACBITS, x - line.v1->m_x);
}

void DoomMapFormat::iterateSpechit(Mobj* thing, Fixed oldx, Fixed oldy) {
    auto& map = m_game->m_map;
    for (auto& line : map.m_specHits) {
        if (line->special) { // see if the line was crossed
            int oldside = pointOnLineSide(oldx, oldy, *line);
            if (oldside != pointOnLineSide(thing->x, thing->y, *line)) {
                crossSpecialLine(line, oldside, thing, false);
            }
        }
    }
}

void DoomMapFormat::crossSpecialLine(Linedef* line, int side, Mobj* thing, bool bossaction) {
    // TODO cross special line
}

int DoomMapFormat::pointOnDivlineSide(Fixed x, Fixed y, const Divline& line) {
    return !line.m_dx ? x <= line.m_x ? line.m_dy > 0 : line.m_dy < 0
        : !line.m_dy  ? y <= line.m_y ? line.m_dx < 0 : line.m_dx > 0
        : (line.m_dy ^ line.m_dx ^ (x -= line.m_x) ^ (y -= line.m_y)) < 0
        ? (line.m_dy ^ x) < 0
        : Fixed::mul(y >> 8, line.m_dx >> 8) >= Fixed::mul(line.m_dy >> 8, x >> 8);
}

bool DoomMapFormat::mobjInSpecialSector(Mobj* mobj) {
    if (m_game->isMBF21()) {
        Player* player = dyn_cast<Player>(mobj);
        Sector* sector = mobj->subsector->sector;

        if (sector->special & KILL_MONSTERS_MASK && mobj->z == mobj->floorz && !player && mobj->flags & MF_SHOOTABLE &&
            !(mobj->flags & MF_FLOAT)) {
            mobj->dealDamage(nullptr, nullptr, 10000);

            // must have been removed
            if (mobj->isMarkedForDeletion())
                return true;
        }
    }

    return false;
}

void DoomMapFormat::playerThrust(Player* player, Angle angle, Fixed move) {
    player->momx += Fixed::mul(move, m_game->m_fineCosine[angle]);
    player->momy += Fixed::mul(move, m_game->m_fineSine[angle]);
}

void DoomMapFormat::verticalDoor(Door* door) {
    CrushResult res;

    // Is the door waiting, going up, or going down?
    switch (door->direction) {
    case 0:
        // Door is waiting
        if (!--door->topcountdown) // downcount and check
        {
            switch (door->type) {
            case blazeRaise:
            case genBlazeRaise:
                door->direction = -1; // time to go back down
                // S_StartSectorSound(door->sector, sfx_bdcls); TODO sound
                break;

            case normal:
            case genRaise:
            case vld_normal:
                door->direction = -1; // time to go back down
                // S_StartSectorSound(door->sector, g_sfx_dorcls);
                break;

            case close30ThenOpen:
            case genCdO:
            case vld_close30ThenOpen:
                door->direction = 1; // time to go back up
                // S_StartSectorSound(door->sector, g_sfx_doropn);
                break;

            case genBlazeCdO:
                door->direction = 1; // time to go back up
                // S_StartSectorSound(door->sector, sfx_bdopn);
                break;

            default:
                break;
            }
        }
        break;

    case 2:
        // Special case for sector type door that waits before starting
        if (!--door->topcountdown) {
            switch (door->type) {
            case waitRaiseDoor:
            case vld_raiseIn5Mins:
                door->direction = 1; // time to raise then
                door->type = m_game->m_doorNormal; // door acts just like normal 1 DR door now
                // S_StartSectorSound(door->sector, g_sfx_doropn);
                break;

            case waitCloseDoor:
                door->direction = -1;
                door->type = closeDoor;
                // S_StartSectorSound(door->sector, g_sfx_dorcls);

            default:
                break;
            }
        }
        break;
    case -1:
        // Door is moving down
        res = m_game->m_playManager.moveCeilingPlane(
            door->sector, door->speed, door->sector->floorheight, NO_CRUSH, door->direction, false);

        /* killough 10/98: implement gradual lighting effects */
        // e6y: "Tagged doors don't trigger special lighting" handled wrong
        // http://sourceforge.net/tracker/index.php?func=detail&aid=1411400&group_id=148658&atid=772943
        // Old code: if (door->lighttag && door->topheight - door->sector->floorheight)
        // if (door->lighttag && door->topheight - door->sector->floorheight && m_game->m_compLevel >= mbf_compatibility)
        //     EV_LightTurnOnPartway(door->line,
        //                           Fixed::div(door->sector->ceilingheight - door->sector->floorheight,
        //                                      door->topheight - door->sector->floorheight));

        // handle door reaching bottom
        if (res == pastdest) {
            switch (door->type) {
            // regular open and close doors are all done, remove them
            case blazeRaise:
            case blazeClose:
            case genBlazeRaise:
            case genBlazeClose:
                door->sector->m_ceilingdata = nullptr; //jff 2/22/98
                m_game->m_playManager.removeThinker(door->shared_from_this());
                // killough 4/15/98: remove double-closing sound of blazing doors
                // if (comp[comp_blazing])
                // S_StartSectorSound(door->sector, sfx_bdcls);
                break;

            case normal:
            case closeDoor:
            case genRaise:
            case genClose:
                door->sector->m_ceilingdata = nullptr; //jff 2/22/98
                m_game->m_playManager.removeThinker(door->shared_from_this());
                break;

            case vld_normal:
            case vld_close:
                door->sector->m_ceilingdata = nullptr;
                m_game->m_playManager.removeThinker(door->shared_from_this());
                // S_StartSectorSound(door->sector, g_sfx_dorlnd);
                break;

            // close then open doors start waiting
            case close30ThenOpen:
            case vld_close30ThenOpen:
                door->direction = 0;
                door->topcountdown = TICRATE * 30;
                break;

            case genCdO:
            case genBlazeCdO:
                door->direction = 0;
                door->topcountdown = door->topwait; // jff 5/8/98 insert delay
                break;

            default:
                break;
            }
            // e6y: "Tagged doors don't trigger special lighting" handled wrong
            // http://sourceforge.net/tracker/index.php?func=detail&aid=1411400&group_id=148658&atid=772943
            // if (!m_game->isHeretic() && door->lighttag && door->topheight - door->sector->floorheight &&
            //     m_game->m_compLevel < mbf_compatibility)
            //     EV_LightTurnOnPartway(door->line, 0);
        }
        /* jff 1/31/98 turn lighting off in tagged sectors of manual doors
       * killough 10/98: replaced with gradual lighting code
       */
        else if (res == crushed) // handle door meeting obstruction on way down
        {
            switch (door->type) {
            case genClose:
            case genBlazeClose:
            case blazeClose:
            case closeDoor:
            case vld_close: // Close types do not bounce, merely wait
                break;

            case blazeRaise:
            case genBlazeRaise:
                door->direction = 1;
                // if (!comp[comp_blazing]) { TODO comp
                // S_StartSectorSound(door->sector, sfx_bdopn);
                // break;
                // }
                // fallthrough

            default: // other types bounce off the obstruction
                door->direction = 1;
                // S_StartSectorSound(door->sector, g_sfx_doropn);
                break;
            }
        }
        break;

    case 1:
        // Door is moving up
        res = m_game->m_playManager.moveCeilingPlane(
            door->sector, door->speed, door->topheight, NO_CRUSH, door->direction, false);

        /* killough 10/98: implement gradual lighting effects */
        // e6y: "Tagged doors don't trigger special lighting" handled wrong
        // http://sourceforge.net/tracker/index.php?func=detail&aid=1411400&group_id=148658&atid=772943
        // Old code: if (door->lighttag && door->topheight - door->sector->floorheight)
        // if (door->lighttag && door->topheight - door->sector->floorheight && m_game->m_compLevel >= mbf_compatibility)
        //     EV_LightTurnOnPartway(door->line,
        //                           Fixed::div(door->sector->ceilingheight - door->sector->floorheight,
        //                                      door->topheight - door->sector->floorheight));

        // handle door reaching the top
        if (res == pastdest) {
            switch (door->type) {
            case blazeRaise: // regular open/close doors start waiting
            case normal:
            case genRaise:
            case genBlazeRaise:
            case vld_normal:
                door->direction = 0; // wait at top with delay
                door->topcountdown = door->topwait;
                break;

            case close30ThenOpen: // close and close/open doors are done
            case blazeOpen:
            case openDoor:
            case genBlazeOpen:
            case genOpen:
            case genCdO:
            case genBlazeCdO:
                door->sector->m_ceilingdata = nullptr; //jff 2/22/98
                m_game->m_playManager.removeThinker(door->shared_from_this());
                break;

            case vld_close30ThenOpen:
            case vld_open:
                door->sector->m_ceilingdata = nullptr; //jff 2/22/98
                m_game->m_playManager.removeThinker(door->shared_from_this());
                // S_StopSound(&door->sector->soundorg);
                break;

            default:
                break;
            }

            /* jff 1/31/98 turn lighting on in tagged sectors of manual doors
   * killough 10/98: replaced with gradual lighting code */
            // e6y: "Tagged doors don't trigger special lighting" handled wrong
            // http://sourceforge.net/tracker/index.php?func=detail&aid=1411400&group_id=148658&atid=772943
            // if (!m_game->isHeretic() && door->lighttag && door->topheight - door->sector->floorheight &&
            //     m_game->m_compLevel < mbf_compatibility)
            //     EV_LightTurnOnPartway(door->line, FRACUNIT); TODO lighting
        }
        break;
    }
}

void DoomMapFormat::platRaise(Plat* plat) {
    CrushResult res;

    PlayManager& p = m_game->m_playManager;

    // handle plat moving, up, down, waiting, or in stasis,
    switch (plat->status) {
    case up: // plat moving up
        res = p.moveFloorPlane(plat->sector, plat->speed, plat->high, plat->crush, 1, false);

        // if (heretic && !(leveltime & 31)) { TODO sound
        //     S_LoopSectorSound(plat->sector, g_sfx_stnmov_plats, 32);
        // }

        // if a pure raise type, make the plat moving sound
        // if (plat->type == raiseAndChange || plat->type == raiseToNearestAndChange) {
        //     if (!(p.m_levelTime & 7))
        //         S_LoopSectorSound(plat->sector, g_sfx_stnmov_plats, 8);
        // }

        // if encountered an obstacle, and not a crush type, reverse direction
        if (res == crushed && plat->crush == NO_CRUSH) {
            plat->count = plat->wait;
            plat->status = down;
            // S_StartSectorSound(plat->sector, g_sfx_pstart);

            if (m_game->hasDemoCompatibility() &&
                (plat->type == raiseToNearestAndChange || plat->type == raiseAndChange)) {
                // For these types vanilla did not initialize plat->low in EV_DoPlat,
                // so they may descend to any depth, or not at all.
                // See https://sourceforge.net/p/prboom-plus/bugs/211/ .
                // lprintf(LO_WARN,
                //         "T_PlatRaise: raise-and-change type has reversed "
                //         "direction in compatibility mode - may lead to desync\n"
                //         " gametic: %d sector: %d complevel: %d\n",
                //         gametic,
                //         plat->sector->iSectorID,
                //         compatibility_level);
            }
        } else // else handle reaching end of up stroke
        {
            if (res == pastdest) // end of stroke
            {
                // if not an instant toggle type, wait, make plat stop sound
                if (plat->type != toggleUpDn) {
                    plat->count = plat->wait;
                    plat->status = waiting;
                    // S_StartSectorSound(plat->sector, g_sfx_pstop);
                } else // else go into stasis awaiting next toggle activation
                {
                    plat->oldstatus = plat->status; //jff 3/14/98 after action wait
                    plat->status = in_stasis; //for reactivation of toggle
                }

                // lift types and pure raise types are done at end of up stroke
                // only the perpetual type waits then goes back up
                switch (plat->type) {
                case blazeDWUS:
                case downWaitUpStay:
                case raiseAndChange:
                case raiseToNearestAndChange:
                case genLift:
                    if (m_game->isHeretic() && plat->type == raiseToNearestAndChange)
                        break;
                    p.removeActivePlat(plat); // killough
                default:
                    break;
                }
            }
        }
        break;

    case down: // plat moving down
        res = p.moveFloorPlane(plat->sector, plat->speed, plat->low, NO_CRUSH, -1, false);

        // handle reaching end of down stroke
        if (res == pastdest) {
            // if not an instant toggle, start waiting, make plat stop sound
            if (plat->type != toggleUpDn) //jff 3/14/98 toggle up down
            { // is silent, instant, no waiting
                plat->count = plat->wait;
                plat->status = waiting;
                // S_StartSectorSound(plat->sector, g_sfx_pstop);
            } else // instant toggles go into stasis awaiting next activation
            {
                plat->oldstatus = plat->status; //jff 3/14/98 after action wait
                plat->status = in_stasis; //for reactivation of toggle
            }

            //jff 1/26/98 remove the plat if it bounced so it can be tried again
            //only affects plats that raise and bounce
            //killough 1/31/98: relax compatibility to demo_compatibility

            // remove the plat if its a pure raise type
            // if (!comp[comp_floors]) { TODO comp
            switch (plat->type) {
            case raiseAndChange:
            case raiseToNearestAndChange:
                p.removeActivePlat(plat);
            default:
                break;
            }
            // }
        } else if (m_game->isHeretic() && !(p.m_levelTime & 31)) {
            // S_LoopSectorSound(plat->sector, g_sfx_stnmov_plats, 32);
        }
        break;

    case waiting: // plat is waiting
        if (!--plat->count) // downcount and check for delay elapsed
        {
            if (plat->sector->floorheight == plat->low)
                plat->status = up; // if at bottom, start up
            else
                plat->status = down; // if at top, start down

            // make plat start sound
            // S_StartSectorSound(plat->sector, g_sfx_pstart);
        }
        break; //jff 1/27/98 don't pickup code added later to in_stasis

    case in_stasis: // do nothing if in stasis
        break;
    }
}

void DoomMapFormat::moveFloor(Floor* floor) {
    PlayManager& p = m_game->m_playManager;

    CrushResult res;

    // [RH] Handle resetting stairs
    if (floor->type == floorBuildStair || floor->type == floorWaitStair) {
        if (floor->resetDelayCount) {
            floor->resetDelayCount--;
            if (!floor->resetDelayCount) {
                floor->floordestheight = floor->resetHeight;
                floor->direction = -floor->direction;
                floor->type = floorResetStair;
                floor->delayCount = 0;
            }
        }
        if (floor->delayCount) {
            floor->delayCount--;
            return;
        }

        if (floor->type == floorWaitStair)
            return;
    }

    res = p.moveFloorPlane(
        floor->sector, floor->speed, floor->floordestheight, floor->crush, floor->direction, floor->hexencrush);

    if (floor->delayTotal && floor->type == floorBuildStair) {
        if ((floor->direction == 1 && floor->sector->floorheight >= floor->stairsDelayHeight) ||
            (floor->direction == -1 && floor->sector->floorheight <= floor->stairsDelayHeight)) {
            floor->delayCount = floor->delayTotal;
            floor->stairsDelayHeight += floor->stairsDelayHeightDelta;
        }
    }

    // if (!(p.m_levelTime & 7)) // make the floormove sound TODO sound
    //     S_LoopSectorSound(floor->sector, g_sfx_stnmov, 8);

    if (res == pastdest) // if destination height is reached
    {
        // if (heretic && floor->type == buildStair) {
        //     S_StartSectorSound(floor->sector, heretic_sfx_pstop);
        // }

        if (floor->type == floorBuildStair)
            floor->type = floorWaitStair;

        if (floor->type != floorWaitStair || !floor->resetDelayCount) {
            if (floor->direction == 1) // going up
            {
                switch (floor->type) // handle texture/type changes
                {
                case donutRaise:
                case genFloorChgT:
                case genFloorChg0:
                    floor->sector->transferSpecial(floor->newspecial);
                    //fall thru
                case genFloorChg:
                    floor->sector->floorpic = floor->texture;
                    break;
                default:
                    break;
                }
            } else if (floor->direction == -1) // going down
            {
                switch (floor->type) // handle texture/type changes
                {
                case floorLowerAndChange:
                case lowerAndChange:
                case genFloorChgT:
                case genFloorChg0:
                    floor->sector->transferSpecial(floor->newspecial);
                    //fall thru
                case genFloorChg:
                    floor->sector->floorpic = floor->texture;
                    break;
                default:
                    break;
                }
            }

            floor->sector->m_floordata = nullptr;
            p.removeThinker(floor->shared_from_this());

            //jff 2/26/98 implement stair retrigger lockout while still building
            // note this only applies to the retriggerable generalized stairs

            if (floor->sector->stairlock == -2) // if this sector is stairlocked
            {
                Sector* sec = floor->sector;
                sec->stairlock = -1; // thinker done, promote lock to -1

                while (sec->prevsec != -1 && m_game->m_map.m_sectors[sec->prevsec].stairlock != -2)
                    sec = &m_game->m_map.m_sectors[sec->prevsec]; // search for a non-done thinker
                if (sec->prevsec == -1) // if all thinkers previous are done
                {
                    sec = floor->sector; // search forward
                    while (sec->nextsec != -1 && m_game->m_map.m_sectors[sec->nextsec].stairlock != -2)
                        sec = &m_game->m_map.m_sectors[sec->nextsec];
                    if (sec->nextsec == -1) // if all thinkers ahead are done too
                    {
                        while (sec->prevsec != -1) // clear all locks
                        {
                            sec->stairlock = 0;
                            sec = &m_game->m_map.m_sectors[sec->prevsec];
                        }
                        sec->stairlock = 0;
                    }
                }
            }

            // Moving floors (but not plats) in versions <= v1.2 did not
            // make floor stop sound
            // if (m_game->m_compLevel > doom_12_compatibility)
            //     S_StartSectorSound(floor->sector, sfx_pstop);
        }
    }
}

void DoomMapFormat::moveCeiling(Ceiling* ceiling) {
    PlayManager& p = m_game->m_playManager;

    CrushResult res;

    switch (ceiling->direction) {
    case 0:
        // If ceiling in stasis, do nothing
        break;

    case 1:
        // Ceiling is moving up
        res = p.moveCeilingPlane(
            ceiling->sector, ceiling->speed, ceiling->topheight, NO_CRUSH, ceiling->direction, false);

        // if not silent, make moving sound
        // if (!(p.m_levelTime & 7) && !ceiling->silent) TODO sound
        //     S_LoopSectorSound(ceiling->sector, g_sfx_stnmov, 8);

        // handle reaching destination height
        if (res == pastdest) {
            switch (ceiling->type) {
            // plain movers are just removed
            case raiseToHighest:
            case genCeiling:
                p.removeActiveCeiling(ceiling);
                break;

            // movers with texture change, change the texture then get removed
            case genCeilingChgT:
            case genCeilingChg0:
                ceiling->sector->transferSpecial(ceiling->newspecial);
                // fallthrough
            case genCeilingChg:
                ceiling->sector->ceilingpic = ceiling->texture;
                p.removeActiveCeiling(ceiling);
                break;

            // crushers reverse direction at the top
            case silentCrushAndRaise:
                // S_StartSectorSound(ceiling->sector, sfx_pstop); TODO sound
                // fallthrough
            case genSilentCrusher:
            case genCrusher:
            case fastCrushAndRaise:
            case crushAndRaise:
                ceiling->direction = -1;
                break;

            case ceilCrushAndRaise:
                ceiling->direction = -1;
                ceiling->speed = ceiling->oldspeed;
                // if (ceiling->silent == 1)
                //     S_StartSectorSound(ceiling->sector, sfx_pstop);
                break;

            default:
                if (m_game->m_mapFormat->zdoom)
                    p.removeActiveCeiling(ceiling);
                break;
            }
        }
        break;

    case -1:
        // Ceiling moving down
        res = p.moveCeilingPlane(ceiling->sector,
                                 ceiling->speed,
                                 ceiling->bottomheight,
                                 ceiling->crush,
                                 ceiling->direction,
                                 ceiling->crushmode == crushHexen);

        // if not silent, make moving sound
        // if (!(p.m_levelTime & 7) && !ceiling->silent)
        //     S_LoopSectorSound(ceiling->sector, g_sfx_stnmov, 8);

        // handle reaching destination height
        if (res == pastdest) {
            switch (ceiling->type) {
            // 02/09/98 jff change slow crushers' speed back to normal
            // start back up
            case genSilentCrusher:
            case genCrusher:
                if (ceiling->oldspeed < CEILSPEED * 3)
                    ceiling->speed = ceiling->oldspeed;
                ceiling->direction = 1; //jff 2/22/98 make it go back up!
                break;

            // make platform stop at bottom of all crusher strokes
            // except generalized ones, reset speed, start back up
            case silentCrushAndRaise:
                // S_StartSectorSound(ceiling->sector, sfx_pstop);
                // fallthrough
            case crushAndRaise:
                ceiling->speed = CEILSPEED;
                // fallthrough
            case fastCrushAndRaise:
                ceiling->direction = 1;
                break;

            // in the case of ceiling mover/changer, change the texture
            // then remove the active ceiling
            case genCeilingChgT:
            case genCeilingChg0:
                ceiling->sector->transferSpecial(ceiling->newspecial);
                // fallthrough
            case genCeilingChg:
                ceiling->sector->ceilingpic = ceiling->texture;
                p.removeActiveCeiling(ceiling);
                break;

            // all other case, just remove the active ceiling
            case lowerAndCrush:
            case lowerToFloor:
            case lowerToLowest:
            case lowerToMaxFloor:
            case genCeiling:
                p.removeActiveCeiling(ceiling);
                break;

            case ceilCrushAndRaise:
            case ceilCrushRaiseAndStay:
                ceiling->speed = ceiling->speed2;
                ceiling->direction = 1;
                // if (ceiling->silent == 1)
                //     S_StartSectorSound(ceiling->sector, sfx_pstop);
                break;

            default:
                if (m_game->m_mapFormat->zdoom)
                    p.removeActiveCeiling(ceiling);
                break;
            }
        } else // ( res != pastdest )
        {
            // handle the crusher encountering an obstacle
            if (res == crushed) {
                switch (ceiling->type) {
                //jff 02/08/98 slow down slow crushers on obstacle
                case genCrusher:
                case genSilentCrusher:
                    if (ceiling->oldspeed < CEILSPEED * 3)
                        ceiling->speed = CEILSPEED / 8;
                    break;
                case silentCrushAndRaise:
                case crushAndRaise:
                case lowerAndCrush:
                    ceiling->speed = CEILSPEED / 8;
                    break;

                case ceilCrushAndRaise:
                case ceilLowerAndCrush:
                    if (ceiling->crushmode == crushSlowdown)
                        ceiling->speed = FRACUNIT / 8;
                    break;

                default:
                    break;
                }
            }
        }
        break;
    }
}

}