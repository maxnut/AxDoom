#include "map_format.hpp"
#include "doom/fixed.hpp"
#include "doom/info.hpp"
#include "doom/game.hpp"
#include "doom/play/ceiling.hpp"
#include "doom/play/door.hpp"
#include "doom/play/floor.hpp"
#include "doom/play/plat.hpp"
#include "doom/specials.hpp"
#include "doom/math.hpp"
#include "play/forces.hpp"
#include "utils.hpp"
#include "wad_manager.hpp"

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
    if (!node.dx) return x <= node.x ? node.dy > 0 : node.dy < 0;

    if (!node.dy) return y <= node.y ? node.dx < 0 : node.dx > 0;

    x -= node.x;
    y -= node.y;

    // Try to quickly decide by looking at sign bits.
    if ((node.dy ^ node.dx ^ x ^ y) < 0) return (node.dy ^ x) < 0; // (left is negative)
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
    while (!map.m_specHits.empty()) {
        auto* line = map.m_specHits.back();
        map.m_specHits.pop_back();
        if (line->special) // see if the line was crossed
        {
            int oldside = pointOnLineSide(oldx, oldy, *line);
            if (oldside != pointOnLineSide(thing->x, thing->y, *line)) {
                crossSpecialLine(line, oldside, thing, false);
            }
        }
    }
}

void DoomMapFormat::crossSpecialLine(Linedef* line, int side, Mobj* thing, bool bossaction) {
    int ok;
    auto& p = m_game->m_playManager;

    // dsda_WatchLineActivation(line, thing);

    Player* thingPlayer = thing->player;

    //  Things that should never trigger lines
    //
    // e6y: Improved support for Doom v1.2
    if (m_game->m_compLevel == doom_12_compatibility) {
        if (line->special > 98 && line->special != 104) {
            return;
        }
    } else {
        if (!thingPlayer && !bossaction) {
            // Things that should NOT trigger specials...
            switch (thing->type) {
            case MT_ROCKET:
            case MT_PLASMA:
            case MT_BFG:
            case MT_TROOPSHOT:
            case MT_HEADSHOT:
            case MT_BRUISERSHOT:
                return;
                break;

            default:
                break;
            }
        }
    }

    //jff 02/04/98 add check here for generalized lindef types
    if (!m_game->hasDemoCompatibility()) // generalized types not recognized if old demo
    {
        // pointer to line function is NULL by default, set non-null if
        // line special is walkover generalized linedef type
        std::function<int(Linedef*)> linefunc = nullptr;

        // check each range of generalized linedefs
        if ((unsigned)line->special >= GenEnd) {
            // Out of range for GenFloors
        } else if ((unsigned)line->special >= GenFloorBase) {
            if (!thingPlayer && !bossaction)
                if ((line->special & FloorChange) || !(line->special & FloorModel))
                    return; // FloorModel is "Allow Monsters" if FloorChange is 0
            if (!line->special_args[0]) //jff 2/27/98 all walk generalized types require tag
                return;
            linefunc = [&](Linedef* line) { return p.doGenFloor(line); };
        } else if ((unsigned)line->special >= GenCeilingBase) {
            if (!thingPlayer && !bossaction)
                if ((line->special & CeilingChange) || !(line->special & CeilingModel))
                    return; // CeilingModel is "Allow Monsters" if CeilingChange is 0
            if (!line->special_args[0]) //jff 2/27/98 all walk generalized types require tag
                return;
            linefunc = [&](Linedef* line) { return p.doGenCeiling(line); };
        } else if ((unsigned)line->special >= GenDoorBase) {
            if (!thingPlayer && !bossaction) {
                if (!(line->special & DoorMonster)) return; // monsters disallowed from this door
                if (line->flags & ML_SECRET) // they can't open secret doors either
                    return;
            }
            if (!line->special_args[0]) //3/2/98 move outside the monster check
                return;
            linefunc = [&](Linedef* line) { return p.doGenDoor(line); };
        } else if ((unsigned)line->special >= GenLockedBase) {
            if (!thingPlayer || bossaction) // boss actions can't handle locked doors
                return; // monsters disallowed from unlocking doors
            if (((line->special & TriggerType) == WalkOnce) ||
                ((line->special & TriggerType) ==
                 WalkMany)) { //jff 4/1/98 check for being a walk type before reporting door type
                if (!p.canUnlockGenDoor(line, thingPlayer)) return;
            } else
                return;
            linefunc = [&](Linedef* line) { return p.doGenLockedDoor(line); };
        } else if ((unsigned)line->special >= GenLiftBase) {
            if (!thingPlayer && !bossaction)
                if (!(line->special & LiftMonster)) return; // monsters disallowed
            if (!line->special_args[0]) //jff 2/27/98 all walk generalized types require tag
                return;
            linefunc = [&](Linedef* line) { return p.doGenLift(line); };
        } else if ((unsigned)line->special >= GenStairsBase) {
            if (!thingPlayer && !bossaction)
                if (!(line->special & StairMonster)) return; // monsters disallowed
            if (!line->special_args[0]) //jff 2/27/98 all walk generalized types require tag
                return;
            linefunc = [&](Linedef* line) { return p.doGenStairs(line); };
        } else if (m_game->isMBF21() && (unsigned)line->special >= GenCrusherBase) {
            // haleyjd 06/09/09: This was completely forgotten in BOOM, disabling
            // all generalized walk-over crusher types!
            if (!thingPlayer && !bossaction)
                if (!(line->special & StairMonster)) return; // monsters disallowed
            if (!line->special_args[0]) //jff 2/27/98 all walk generalized types require tag
                return;
            linefunc = [&](Linedef* line) { return p.doGenCrusher(line); };
        }

        if (linefunc) // if it was a valid generalized type
            switch ((line->special & TriggerType) >> TriggerTypeShift) {
            case WalkOnce:
                if (linefunc(line)) line->special = 0; // clear special if a walk once type
                return;
            case WalkMany:
                linefunc(line);
                return;
            default: // if not a walk type, do nothing here
                return;
            }
    }

    if (!thingPlayer || bossaction) {
        ok = bossaction;
        switch (line->special) {
        // teleporters are blocked for boss actions.
        case 39: // teleport trigger
        case 97: // teleport retrigger
        case 125: // teleport monsteronly trigger
        case 126: // teleport monsteronly retrigger
            //jff 3/5/98 add ability of monsters etc. to use teleporters
        case 208: //silent thing teleporters
        case 207:
        case 243: //silent line-line teleporter
        case 244: //jff 3/6/98 make fit within DCK's 256 linedef types
        case 262: //jff 4/14/98 add monster only
        case 263: //jff 4/14/98 silent thing,line,line rev types
        case 264: //jff 4/14/98 plus player/monster silent line
        case 265: //            reversed types
        case 266:
        case 267:
        case 268:
        case 269:
            if (bossaction) return;

        case 4: // raise door
        case 10: // plat down-wait-up-stay trigger
        case 88: // plat down-wait-up-stay retrigger
            ok = 1;
            break;
        }
        if (!ok) return;
    }

    if (!p.checkTag(line)) //jff 2/27/98 disallow zero tag on some types
        return;

    // Dispatch on the line special value to the line's action routine
    // If a once only function, and successful, clear the line special

    switch (line->special) {
        // Regular walk once triggers

    case 2:
        // Open Door
        if (p.doDoor(line, openDoor) || m_game->hasDemoCompatibility()) line->special = 0;
        break;

    case 3:
        // Close Door
        if (p.doDoor(line, closeDoor) || m_game->hasDemoCompatibility()) line->special = 0;
        break;

    case 4:
        // Raise Door
        if (p.doDoor(line, normal) || m_game->hasDemoCompatibility()) line->special = 0;
        break;

    case 5:
        // Raise Floor
        if (p.doFloor(line, raiseFloor) || m_game->hasDemoCompatibility()) line->special = 0;
        break;

    case 6:
        // Fast Ceiling Crush & Raise
        if (p.doCeiling(line, fastCrushAndRaise) || m_game->hasDemoCompatibility()) line->special = 0;
        break;

    case 8:
        // Build Stairs
        if (p.buildStairs(line, build8) || m_game->hasDemoCompatibility()) line->special = 0;
        break;

    case 10:
        // PlatDownWaitUp
        if (p.doPlat(line, downWaitUpStay, 0) || m_game->hasDemoCompatibility()) line->special = 0;
        break;

    case 12:
        // Light Turn On - brightest near
        if (p.lightTurnOn(line, 0) || m_game->hasDemoCompatibility()) line->special = 0;
        break;

    case 13:
        // Light Turn On 255
        if (p.lightTurnOn(line, 255) || m_game->hasDemoCompatibility()) line->special = 0;
        break;

    case 16:
        // Close Door 30
        if (p.doDoor(line, close30ThenOpen) || m_game->hasDemoCompatibility()) line->special = 0;
        break;

    case 17:
        // Start Light Strobing
        if (p.startLightStrobing(line) || m_game->hasDemoCompatibility()) line->special = 0;
        break;

    case 19:
        // Lower Floor
        if (p.doFloor(line, lowerFloor) || m_game->hasDemoCompatibility()) line->special = 0;
        break;

    case 22:
        // Raise floor to nearest height and change texture
        if (p.doPlat(line, raiseToNearestAndChange, 0) || m_game->hasDemoCompatibility()) line->special = 0;
        break;

    case 25:
        // Ceiling Crush and Raise
        if (p.doCeiling(line, crushAndRaise) || m_game->hasDemoCompatibility()) line->special = 0;
        break;

    case 30:
        // Raise floor to shortest texture height
        //  on either side of lines.
        if (p.doFloor(line, raiseToTexture) || m_game->hasDemoCompatibility()) line->special = 0;
        break;

    case 35:
        // Lights Very Dark
        if (p.lightTurnOn(line, 35) || m_game->hasDemoCompatibility()) line->special = 0;
        break;

    case 36:
        // Lower Floor (TURBO)
        if (p.doFloor(line, turboLower) || m_game->hasDemoCompatibility()) line->special = 0;
        break;

    case 37:
        // LowerAndChange
        if (p.doFloor(line, lowerAndChange) || m_game->hasDemoCompatibility()) line->special = 0;
        break;

    case 38:
        // Lower Floor To Lowest
        if (p.doFloor(line, lowerFloorToLowest) || m_game->hasDemoCompatibility()) line->special = 0;
        break;

    case 39:
        // TELEPORT! //jff 02/09/98 fix using up with wrong side crossing
        if (m_game->m_mapFormat->evTeleport(0, line->special_args[0], line, side, thing, TELF_VANILLA) ||
            m_game->hasDemoCompatibility())
            line->special = 0;
        break;

    case 40:
        // RaiseCeilingLowerFloor
        if (m_game->hasDemoCompatibility()) {
            p.doCeiling(line, raiseToHighest);
            p.doFloor(line, lowerFloorToLowest); //jff 02/12/98 doesn't work
            line->special = 0;
        } else if (p.doCeiling(line, raiseToHighest))
            line->special = 0;
        break;

    case 44:
        // Ceiling Crush
        if (p.doCeiling(line, lowerAndCrush) || m_game->hasDemoCompatibility()) line->special = 0;
        break;

    case 52:
        // EXIT!
        // killough 10/98: prevent zombies from exiting levels
        if (bossaction || (!(thingPlayer && thingPlayer->playerHealth <= 0 && !m_game->m_comp[comp_zombie])))
            m_game->exitLevel(0);
        break;

    case 53:
        // Perpetual Platform Raise
        if (p.doPlat(line, perpetualRaise, 0) || m_game->hasDemoCompatibility()) line->special = 0;
        break;

    case 54:
        // Platform Stop
        if (p.stopPlat(line) || m_game->hasDemoCompatibility()) line->special = 0;
        break;

    case 56:
        // Raise Floor Crush
        if (p.doFloor(line, raiseFloorCrush) || m_game->hasDemoCompatibility()) line->special = 0;
        break;

    case 57:
        // Ceiling Crush Stop
        if (p.ceilingCrushStop(line) || m_game->hasDemoCompatibility()) line->special = 0;
        break;

    case 58:
        // Raise Floor 24
        if (p.doFloor(line, raiseFloor24) || m_game->hasDemoCompatibility()) line->special = 0;
        break;

    case 59:
        // Raise Floor 24 And Change
        if (p.doFloor(line, raiseFloor24AndChange) || m_game->hasDemoCompatibility()) line->special = 0;
        break;

    case 100:
        // Build Stairs Turbo 16
        if (p.buildStairs(line, turbo16) || m_game->hasDemoCompatibility()) line->special = 0;
        break;

    case 104:
        // Turn lights off in sector(tag)
        if (p.turnTagLightsOff(line) || m_game->hasDemoCompatibility()) line->special = 0;
        break;

    case 108:
        // Blazing Door Raise (faster than TURBO!)
        if (p.doDoor(line, blazeRaise) || m_game->hasDemoCompatibility()) line->special = 0;
        break;

    case 109:
        // Blazing Door Open (faster than TURBO!)
        if (p.doDoor(line, blazeOpen) || m_game->hasDemoCompatibility()) line->special = 0;
        break;

    case 110:
        // Blazing Door Close (faster than TURBO!)
        if (p.doDoor(line, blazeClose) || m_game->hasDemoCompatibility()) line->special = 0;
        break;

    case 119:
        // Raise floor to nearest surr. floor
        if (p.doFloor(line, raiseFloorToNearest) || m_game->hasDemoCompatibility()) line->special = 0;
        break;

    case 121:
        // Blazing PlatDownWaitUpStay
        if (p.doPlat(line, blazeDWUS, 0) || m_game->hasDemoCompatibility()) line->special = 0;
        break;

    case 124:
        // Secret EXIT
        // killough 10/98: prevent zombies from exiting levels
        // CPhipps - change for lxdoom's compatibility handling
        if (bossaction || (!(thingPlayer && thingPlayer->playerHealth <= 0 && !m_game->m_comp[comp_zombie])))
            m_game->secretExitLevel(0);
        break;

    case 125:
        // TELEPORT MonsterONLY
        if (!thingPlayer &&
            (m_game->m_mapFormat->evTeleport(0, line->special_args[0], line, side, thing, TELF_VANILLA) ||
             m_game->hasDemoCompatibility()))
            line->special = 0;
        break;

    case 130:
        // Raise Floor Turbo
        if (p.doFloor(line, raiseFloorTurbo) || m_game->hasDemoCompatibility()) line->special = 0;
        break;

    case 141:
        // Silent Ceiling Crush & Raise
        if (p.doCeiling(line, silentCrushAndRaise) || m_game->hasDemoCompatibility()) line->special = 0;
        break;

        // Regular walk many retriggerable

    case 72:
        // Ceiling Crush
        p.doCeiling(line, lowerAndCrush);
        break;

    case 73:
        // Ceiling Crush and Raise
        p.doCeiling(line, crushAndRaise);
        break;

    case 74:
        // Ceiling Crush Stop
        p.ceilingCrushStop(line);
        break;

    case 75:
        // Close Door
        p.doDoor(line, closeDoor);
        break;

    case 76:
        // Close Door 30
        p.doDoor(line, close30ThenOpen);
        break;

    case 77:
        // Fast Ceiling Crush & Raise
        p.doCeiling(line, fastCrushAndRaise);
        break;

    case 79:
        // Lights Very Dark
        p.lightTurnOn(line, 35);
        break;

    case 80:
        // Light Turn On - brightest near
        p.lightTurnOn(line, 0);
        break;

    case 81:
        // Light Turn On 255
        p.lightTurnOn(line, 255);
        break;

    case 82:
        // Lower Floor To Lowest
        p.doFloor(line, lowerFloorToLowest);
        break;

    case 83:
        // Lower Floor
        p.doFloor(line, lowerFloor);
        break;

    case 84:
        // LowerAndChange
        p.doFloor(line, lowerAndChange);
        break;

    case 86:
        // Open Door
        p.doDoor(line, openDoor);
        break;

    case 87:
        // Perpetual Platform Raise
        p.doPlat(line, perpetualRaise, 0);
        break;

    case 88:
        // PlatDownWaitUp
        p.doPlat(line, downWaitUpStay, 0);
        break;

    case 89:
        // Platform Stop
        p.stopPlat(line);
        break;

    case 90:
        // Raise Door
        p.doDoor(line, normal);
        break;

    case 91:
        // Raise Floor
        p.doFloor(line, raiseFloor);
        break;

    case 92:
        // Raise Floor 24
        p.doFloor(line, raiseFloor24);
        break;

    case 93:
        // Raise Floor 24 And Change
        p.doFloor(line, raiseFloor24AndChange);
        break;

    case 94:
        // Raise Floor Crush
        p.doFloor(line, raiseFloorCrush);
        break;

    case 95:
        // Raise floor to nearest height
        // and change texture.
        p.doPlat(line, raiseToNearestAndChange, 0);
        break;

    case 96:
        // Raise floor to shortest texture height
        // on either side of lines.
        p.doFloor(line, raiseToTexture);
        break;

    case 97:
        // TELEPORT!
        m_game->m_mapFormat->evTeleport(0, line->special_args[0], line, side, thing, TELF_VANILLA);
        break;

    case 98:
        // Lower Floor (TURBO)
        p.doFloor(line, turboLower);
        break;

    case 105:
        // Blazing Door Raise (faster than TURBO!)
        p.doDoor(line, blazeRaise);
        break;

    case 106:
        // Blazing Door Open (faster than TURBO!)
        p.doDoor(line, blazeOpen);
        break;

    case 107:
        // Blazing Door Close (faster than TURBO!)
        p.doDoor(line, blazeClose);
        break;

    case 120:
        // Blazing PlatDownWaitUpStay.
        p.doPlat(line, blazeDWUS, 0);
        break;

    case 126:
        // TELEPORT MonsterONLY.
        if (!thingPlayer) m_game->m_mapFormat->evTeleport(0, line->special_args[0], line, side, thing, TELF_VANILLA);
        break;

    case 128:
        // Raise To Nearest Floor
        p.doFloor(line, raiseFloorToNearest);
        break;

    case 129:
        // Raise Floor Turbo
        p.doFloor(line, raiseFloorTurbo);
        break;

        // Extended walk triggers

        // jff 1/29/98 added new linedef types to fill all functions out so that
        // all have varieties SR, S1, WR, W1

        // killough 1/31/98: "factor out" compatibility test, by
        // adding inner switch qualified by compatibility flag.
        // relax test to m_game->hasDemoCompatibility()

        // killough 2/16/98: Fix problems with W1 types being cleared too early

    default:
        if (!m_game->hasDemoCompatibility()) switch (line->special) {
                // Extended walk once triggers

            case 142:
                // Raise Floor 512
                // 142 W1  p.doFloor(raiseFloor512)
                if (p.doFloor(line, raiseFloor512)) line->special = 0;
                break;

            case 143:
                // Raise Floor 24 and change
                // 143 W1  p.doPlat(raiseAndChange,24)
                if (p.doPlat(line, raiseAndChange, 24)) line->special = 0;
                break;

            case 144:
                // Raise Floor 32 and change
                // 144 W1  p.doPlat(raiseAndChange,32)
                if (p.doPlat(line, raiseAndChange, 32)) line->special = 0;
                break;

            case 145:
                // Lower Ceiling to Floor
                // 145 W1  p.doCeiling(lowerToFloor)
                if (p.doCeiling(line, lowerToFloor)) line->special = 0;
                break;

            case 146:
                // Lower Pillar, Raise Donut
                // 146 W1  DoDonut()
                if (p.doDonut(line)) line->special = 0;
                break;

            case 199:
                // Lower ceiling to lowest surrounding ceiling
                // 199 W1 p.doCeiling(lowerToLowest)
                if (p.doCeiling(line, lowerToLowest)) line->special = 0;
                break;

            case 200:
                // Lower ceiling to highest surrounding floor
                // 200 W1 p.doCeiling(lowerToMaxFloor)
                if (p.doCeiling(line, lowerToMaxFloor)) line->special = 0;
                break;

            case 207:
                // killough 2/16/98: W1 silent teleporter (normal kind)
                if (m_game->m_mapFormat->evTeleport(0, line->special_args[0], line, side, thing, TELF_SILENT))
                    line->special = 0;
                break;

                //jff 3/16/98 renumber 215->153
            case 153: //jff 3/15/98 create texture change no motion type
                // Texture/Type Change Only (Trig)
                // 153 W1 Change Texture/Type Only
                if (p.doChange(line, trigChangeOnly, line->special_args[0])) line->special = 0;
                break;

            case 239: //jff 3/15/98 create texture change no motion type
                // Texture/Type Change Only (Numeric)
                // 239 W1 Change Texture/Type Only
                if (p.doChange(line, numChangeOnly, line->special_args[0])) line->special = 0;
                break;

            case 219:
                // Lower floor to next lower neighbor
                // 219 W1 Lower Floor Next Lower Neighbor
                if (p.doFloor(line, lowerFloorToNearest)) line->special = 0;
                break;

            case 227:
                // Raise elevator next floor
                // 227 W1 Raise Elevator next floor
                if (p.doElevator(line, elevateUp)) line->special = 0;
                break;

            case 231:
                // Lower elevator next floor
                // 231 W1 Lower Elevator next floor
                if (p.doElevator(line, elevateDown)) line->special = 0;
                break;

            case 235:
                // Elevator to current floor
                // 235 W1 Elevator to current floor
                if (p.doElevator(line, elevateCurrent)) line->special = 0;
                break;

            case 243: //jff 3/6/98 make fit within DCK's 256 linedef types
                // killough 2/16/98: W1 silent teleporter (linedef-linedef kind)
                if (p.silentLineTeleport(line, side, thing, line->special_args[0], false)) line->special = 0;
                break;

            case 262: //jff 4/14/98 add silent line-line reversed
                if (p.silentLineTeleport(line, side, thing, line->special_args[0], true)) line->special = 0;
                break;

            case 264: //jff 4/14/98 add monster-only silent line-line reversed
                if (!thingPlayer && p.silentLineTeleport(line, side, thing, line->special_args[0], true))
                    line->special = 0;
                break;

            case 266: //jff 4/14/98 add monster-only silent line-line
                if (!thingPlayer && p.silentLineTeleport(line, side, thing, line->special_args[0], false))
                    line->special = 0;
                break;

            case 268: //jff 4/14/98 add monster-only silent
                if (!thingPlayer &&
                    m_game->m_mapFormat->evTeleport(0, line->special_args[0], line, side, thing, TELF_SILENT))
                    line->special = 0;
                break;

                //jff 1/29/98 end of added W1 linedef types

                // Extended walk many retriggerable

                //jff 1/29/98 added new linedef types to fill all functions
                //out so that all have varieties SR, S1, WR, W1

            case 147:
                // Raise Floor 512
                // 147 WR  p.doFloor(raiseFloor512)
                p.doFloor(line, raiseFloor512);
                break;

            case 148:
                // Raise Floor 24 and Change
                // 148 WR  p.doPlat(raiseAndChange,24)
                p.doPlat(line, raiseAndChange, 24);
                break;

            case 149:
                // Raise Floor 32 and Change
                // 149 WR  p.doPlat(raiseAndChange,32)
                p.doPlat(line, raiseAndChange, 32);
                break;

            case 150:
                // Start slow silent crusher
                // 150 WR  p.doCeiling(silentCrushAndRaise)
                p.doCeiling(line, silentCrushAndRaise);
                break;

            case 151:
                // RaiseCeilingLowerFloor
                // 151 WR  p.doCeiling(raiseToHighest),
                //         p.doFloor(lowerFloortoLowest)
                p.doCeiling(line, raiseToHighest);
                p.doFloor(line, lowerFloorToLowest);
                break;

            case 152:
                // Lower Ceiling to Floor
                // 152 WR  p.doCeiling(lowerToFloor)
                p.doCeiling(line, lowerToFloor);
                break;

                //jff 3/16/98 renumber 153->256
            case 256:
                // Build stairs, step 8
                // 256 WR BuildStairs(build8)
                p.buildStairs(line, build8);
                break;

                //jff 3/16/98 renumber 154->257
            case 257:
                // Build stairs, step 16
                // 257 WR BuildStairs(turbo16)
                p.buildStairs(line, turbo16);
                break;

            case 155:
                // Lower Pillar, Raise Donut
                // 155 WR  DoDonut()
                p.doDonut(line);
                break;

            case 156:
                // Start lights strobing
                // 156 WR Lights V_StartLightStrobing()
                p.startLightStrobing(line);
                break;

            case 157:
                // Lights to dimmest near
                // 157 WR Lights EV_TurnTagLightsOff()
                p.turnTagLightsOff(line);
                break;

            case 201:
                // Lower ceiling to lowest surrounding ceiling
                // 201 WR p.doCeiling(lowerToLowest)
                p.doCeiling(line, lowerToLowest);
                break;

            case 202:
                // Lower ceiling to highest surrounding floor
                // 202 WR p.doCeiling(lowerToMaxFloor)
                p.doCeiling(line, lowerToMaxFloor);
                break;

            case 208:
                // killough 2/16/98: WR silent teleporter (normal kind)
                m_game->m_mapFormat->evTeleport(0, line->special_args[0], line, side, thing, TELF_SILENT);
                break;

            case 212: //jff 3/14/98 create instant toggle floor type
                // Toggle floor between C and F instantly
                // 212 WR Instant Toggle Floor
                p.doPlat(line, toggleUpDn, 0);
                break;

            //jff 3/16/98 renumber 216->154
            case 154: //jff 3/15/98 create texture change no motion type
                // Texture/Type Change Only (Trigger)
                // 154 WR Change Texture/Type Only
                p.doChange(line, trigChangeOnly, line->special_args[0]);
                break;

            case 240: //jff 3/15/98 create texture change no motion type
                // Texture/Type Change Only (Numeric)
                // 240 WR Change Texture/Type Only
                p.doChange(line, numChangeOnly, line->special_args[0]);
                break;

            case 220:
                // Lower floor to next lower neighbor
                // 220 WR Lower Floor Next Lower Neighbor
                p.doFloor(line, lowerFloorToNearest);
                break;

            case 228:
                // Raise elevator next floor
                // 228 WR Raise Elevator next floor
                p.doElevator(line, elevateUp);
                break;

            case 232:
                // Lower elevator next floor
                // 232 WR Lower Elevator next floor
                p.doElevator(line, elevateDown);
                break;

            case 236:
                // Elevator to current floor
                // 236 WR Elevator to current floor
                p.doElevator(line, elevateCurrent);
                break;

            case 244: //jff 3/6/98 make fit within DCK's 256 linedef types
                // killough 2/16/98: WR silent teleporter (linedef-linedef kind)
                p.silentLineTeleport(line, side, thing, line->special_args[0], false);
                break;

            case 263: //jff 4/14/98 add silent line-line reversed
                p.silentLineTeleport(line, side, thing, line->special_args[0], true);
                break;

            case 265: //jff 4/14/98 add monster-only silent line-line reversed
                if (!thingPlayer) p.silentLineTeleport(line, side, thing, line->special_args[0], true);
                break;

            case 267: //jff 4/14/98 add monster-only silent line-line
                if (!thingPlayer) p.silentLineTeleport(line, side, thing, line->special_args[0], false);
                break;

            case 269: //jff 4/14/98 add monster-only silent
                if (!thingPlayer)
                    m_game->m_mapFormat->evTeleport(0, line->special_args[0], line, side, thing, TELF_SILENT);
                break;

                //jff 1/29/98 end of added WR linedef types
            }
        break;
    }
}

void DoomMapFormat::shootSpecialLine(Mobj* thing, Linedef* line) {
    Player* thingPlayer = thing->player;
    auto& p = m_game->m_playManager;

    //jff 02/04/98 add check here for generalized linedef
    if (!m_game->hasDemoCompatibility()) {
        // pointer to line function is NULL by default, set non-null if
        // line special is gun triggered generalized linedef type
        std::function<int(Linedef*)> linefunc = nullptr;

        // check each range of generalized linedefs
        if ((unsigned)line->special >= GenEnd) {
            // Out of range for GenFloors
        } else if ((unsigned)line->special >= GenFloorBase) {
            if (!thingPlayer)
                if ((line->special & FloorChange) || !(line->special & FloorModel))
                    return; // FloorModel is "Allow Monsters" if FloorChange is 0
            if (!line->special_args[0]) //jff 2/27/98 all gun generalized types require tag
                return;

            linefunc = [&](Linedef* line) { return p.doGenFloor(line); };
        } else if ((unsigned)line->special >= GenCeilingBase) {
            if (!thingPlayer)
                if ((line->special & CeilingChange) || !(line->special & CeilingModel))
                    return; // CeilingModel is "Allow Monsters" if CeilingChange is 0
            if (!line->special_args[0]) //jff 2/27/98 all gun generalized types require tag
                return;
            linefunc = [&](Linedef* line) { return p.doGenCeiling(line); };
        } else if ((unsigned)line->special >= GenDoorBase) {
            if (!thingPlayer) {
                if (!(line->special & DoorMonster)) return; // monsters disallowed from this door
                if (line->flags & ML_SECRET) // they can't open secret doors either
                    return;
            }
            if (!line->special_args[0]) //jff 3/2/98 all gun generalized types require tag
                return;
            linefunc = [&](Linedef* line) { return p.doGenDoor(line); };
        } else if ((unsigned)line->special >= GenLockedBase) {
            if (!thingPlayer) return; // monsters disallowed from unlocking doors
            if (((line->special & TriggerType) == GunOnce) ||
                ((line->special & TriggerType) ==
                 GunMany)) { //jff 4/1/98 check for being a gun type before reporting door type
                if (!p.canUnlockGenDoor(line, thingPlayer)) return;
            } else
                return;
            if (!line->special_args[0]) //jff 2/27/98 all gun generalized types require tag
                return;

            linefunc = [&](Linedef* line) { return p.doGenLockedDoor(line); };
        } else if ((unsigned)line->special >= GenLiftBase) {
            if (!thingPlayer)
                if (!(line->special & LiftMonster)) return; // monsters disallowed
            linefunc = [&](Linedef* line) { return p.doGenLift(line); };
        } else if ((unsigned)line->special >= GenStairsBase) {
            if (!thingPlayer)
                if (!(line->special & StairMonster)) return; // monsters disallowed
            if (!line->special_args[0]) //jff 2/27/98 all gun generalized types require tag
                return;
            linefunc = [&](Linedef* line) { return p.doGenStairs(line); };
        } else if ((unsigned)line->special >= GenCrusherBase) {
            if (!thingPlayer)
                if (!(line->special & StairMonster)) return; // monsters disallowed
            if (!line->special_args[0]) //jff 2/27/98 all gun generalized types require tag
                return;
            linefunc = [&](Linedef* line) { return p.doGenStairs(line); };
        }

        if (linefunc) switch ((line->special & TriggerType) >> TriggerTypeShift) {
            case GunOnce:
                if (linefunc(line)) p.changeSwitchTexture(line, 0);
                return;
            case GunMany:
                if (linefunc(line)) p.changeSwitchTexture(line, 1);
                return;
            default: // if not a gun type, do nothing here
                return;
            }
    }

    // Impacts that other things can activate.
    if (!thingPlayer) {
        int ok = 0;
        switch (line->special) {
        case 46:
            // 46 GR Open door on impact weapon is monster activatable
            ok = 1;
            break;
        }
        if (!ok) return;
    }

    if (!p.checkTag(line)) //jff 2/27/98 disallow zero tag on some types
        return;

    switch (line->special) {
    case 24:
        // 24 G1 raise floor to highest adjacent
        if (p.doFloor(line, raiseFloor) || m_game->hasDemoCompatibility()) p.changeSwitchTexture(line, 0);
        break;

    case 46:
        // 46 GR open door, stay open
        p.doDoor(line, (doom::DoorType)m_game->m_doorOpen);
        p.changeSwitchTexture(line, 1);
        break;

    case 47:
        // 47 G1 raise floor to nearest and change texture and type
        if (p.doPlat(line, raiseToNearestAndChange, 0) || m_game->hasDemoCompatibility())
            p.changeSwitchTexture(line, 0);
        break;

        //jff 1/30/98 added new gun linedefs here
        // killough 1/31/98: added m_game->hasDemoCompatibility() check, added inner switch

    default:
        if (!m_game->hasDemoCompatibility()) switch (line->special) {
            case 197:
                // Exit to next level
                // killough 10/98: prevent zombies from exiting levels
                if (thingPlayer && thingPlayer->playerHealth <= 0 && !m_game->m_comp[comp_zombie]) break;
                p.changeSwitchTexture(line, 0);
                m_game->exitLevel(0);
                break;

            case 198:
                // Exit to secret level
                // killough 10/98: prevent zombies from exiting levels
                if (thingPlayer && thingPlayer->playerHealth <= 0 && !m_game->m_comp[comp_zombie]) break;
                p.changeSwitchTexture(line, 0);
                m_game->secretExitLevel(0);
                break;
                //jff end addition of new gun linedefs
            }
        break;
    }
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
        Player* player = mobj->player;
        Sector* sector = mobj->subsector->sector;

        if (sector->special & KILL_MONSTERS_MASK && mobj->z == mobj->floorz && !player && mobj->flags & MF_SHOOTABLE &&
            !(mobj->flags & MF_FLOAT)) {
            mobj->dealDamage(nullptr, nullptr, 10000);

            // must have been removed
            if (mobj->isMarkedForDeletion()) return true;
        }
    }

    return false;
}

void DoomMapFormat::playerThrust(Player* player, Angle angle, Fixed move) {
    player->mo->momx += Fixed::mul(move, m_game->m_fineCosine[angle]);
    player->mo->momy += Fixed::mul(move, m_game->m_fineSine[angle]);
}

void DoomMapFormat::verticalDoor(Door* door) {
    PlaneMoveResult res;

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
                m_game->startSectorSound(door->sector, sfx_bdcls);
                break;

            case normal:
            case genRaise:
            case vld_normal:
                door->direction = -1; // time to go back down
                m_game->startSectorSound(door->sector, m_game->m_sfxDorcls);
                break;

            case close30ThenOpen:
            case genCdO:
            case vld_close30ThenOpen:
                door->direction = 1; // time to go back up
                m_game->startSectorSound(door->sector, m_game->m_sfxDoropn);
                break;

            case genBlazeCdO:
                door->direction = 1; // time to go back up
                m_game->startSectorSound(door->sector, sfx_bdopn);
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
                m_game->startSectorSound(door->sector, m_game->m_sfxDoropn);
                break;

            case waitCloseDoor:
                door->direction = -1;
                door->type = closeDoor;
                m_game->startSectorSound(door->sector, m_game->m_sfxDorcls);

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
        if (door->lighttag && door->topheight - door->sector->floorheight && m_game->m_compLevel >= mbf_compatibility)
            m_game->m_playManager.lightTurnOnPartway(door->line,
                                                     Fixed::div(door->sector->ceilingheight - door->sector->floorheight,
                                                                door->topheight - door->sector->floorheight));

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
                if (m_game->m_comp[comp_blazing]) m_game->startSectorSound(door->sector, sfx_bdcls);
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
                m_game->startSectorSound(door->sector, m_game->m_sfxDorlnd);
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
            if (!m_game->isHeretic() && door->lighttag && door->topheight - door->sector->floorheight &&
                m_game->m_compLevel < mbf_compatibility)
                m_game->m_playManager.lightTurnOnPartway(door->line, 0);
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
                if (!m_game->m_comp[comp_blazing]) {
                    m_game->startSectorSound(door->sector, sfx_bdopn);
                    break;
                }
                // fallthrough

            default: // other types bounce off the obstruction
                door->direction = 1;
                m_game->startSectorSound(door->sector, m_game->m_sfxDoropn);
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
        if (door->lighttag && door->topheight - door->sector->floorheight && m_game->m_compLevel >= mbf_compatibility)
            m_game->m_playManager.lightTurnOnPartway(door->line,
                                                     Fixed::div(door->sector->ceilingheight - door->sector->floorheight,
                                                                door->topheight - door->sector->floorheight));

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
            if (!m_game->isHeretic() && door->lighttag && door->topheight - door->sector->floorheight &&
                m_game->m_compLevel < mbf_compatibility)
                m_game->m_playManager.lightTurnOnPartway(door->line, FRACUNIT);
        }
        break;
    }
}

void DoomMapFormat::platRaise(Plat* plat) {
    PlaneMoveResult res;

    PlayManager& p = m_game->m_playManager;

    // handle plat moving, up, down, waiting, or in stasis,
    switch (plat->status) {
    case up: // plat moving up
        res = p.moveFloorPlane(plat->sector, plat->speed, plat->high, plat->crush, 1, false);

        if (m_game->isHeretic() && !(p.m_levelTime & 31)) {
            m_game->startSectorSound(plat->sector, m_game->m_sfxStnmovPlats, 32);
        }

        // if a pure raise type, make the plat moving sound
        if (plat->type == raiseAndChange || plat->type == raiseToNearestAndChange) {
            if (!(p.m_levelTime & 7)) m_game->startSectorSound(plat->sector, m_game->m_sfxStnmovPlats, 8);
        }

        // if encountered an obstacle, and not a crush type, reverse direction
        if (res == crushed && plat->crush == NO_CRUSH) {
            plat->count = plat->wait;
            plat->status = down;
            m_game->startSectorSound(plat->sector, m_game->m_sfxPstart);

            if (m_game->hasDemoCompatibility() &&
                (plat->type == raiseToNearestAndChange || plat->type == raiseAndChange)) {
                // For these types vanilla did not initialize plat->low in p.doPlat,
                // so they may descend to any depth, or not at all.
                // See https://sourceforge.net/p/prboom-plus/bugs/211/ .
                spdlog::warn("DoomMapFormat::platRaise: raise-and-change type has reversed "
                             "direction in compatibility mode - may lead to desync\n"
                             " gametic: {} sector: {} complevel: {}\n",
                             m_game->m_gameTic,
                             plat->sector->m_sectorIndex,
                             (int)m_game->m_compLevel);
            }
        } else // else handle reaching end of up stroke
        {
            if (res == pastdest) // end of stroke
            {
                // if not an instant toggle type, wait, make plat stop sound
                if (plat->type != toggleUpDn) {
                    plat->count = plat->wait;
                    plat->status = waiting;
                    m_game->startSectorSound(plat->sector, m_game->m_sfxPstop);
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
                    if (m_game->isHeretic() && plat->type == raiseToNearestAndChange) break;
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
                m_game->startSectorSound(plat->sector, m_game->m_sfxPstop);
            } else // instant toggles go into stasis awaiting next activation
            {
                plat->oldstatus = plat->status; //jff 3/14/98 after action wait
                plat->status = in_stasis; //for reactivation of toggle
            }

            //jff 1/26/98 remove the plat if it bounced so it can be tried again
            //only affects plats that raise and bounce
            //killough 1/31/98: relax compatibility to demo_compatibility

            // remove the plat if its a pure raise type
            if (!m_game->m_comp[comp_floors]) {
                switch (plat->type) {
                case raiseAndChange:
                case raiseToNearestAndChange:
                    p.removeActivePlat(plat);
                default:
                    break;
                }
            }
        } else if (m_game->isHeretic() && !(p.m_levelTime & 31)) {
            m_game->startSectorSound(plat->sector, m_game->m_sfxStnmovPlats, 32);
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
            m_game->startSectorSound(plat->sector, m_game->m_sfxPstart);
        }
        break; //jff 1/27/98 don't pickup code added later to in_stasis

    case in_stasis: // do nothing if in stasis
        break;
    }
}

void DoomMapFormat::moveFloor(Floor* floor) {
    PlayManager& p = m_game->m_playManager;

    PlaneMoveResult res;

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

        if (floor->type == floorWaitStair) return;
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

    if (!(p.m_levelTime & 7)) { // make the floormove sound
        m_game->startSectorSound(floor->sector, m_game->m_sfxStnmov, 8);
    }

    if (res == pastdest) // if destination height is reached
    {
        if (m_game->isHeretic() && floor->type == buildStair) {
            m_game->startSectorSound(floor->sector, heretic_sfx_pstop);
        }

        if (floor->type == floorBuildStair) floor->type = floorWaitStair;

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
                    m_game->m_dirtyOtherSectors.insert(floor->sector);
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
                    m_game->m_dirtyOtherSectors.insert(floor->sector);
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
            if (m_game->m_compLevel > doom_12_compatibility) m_game->startSectorSound(floor->sector, sfx_pstop);
        }
    }
}

void DoomMapFormat::moveCeiling(Ceiling* ceiling) {
    PlayManager& p = m_game->m_playManager;

    PlaneMoveResult res;

    switch (ceiling->direction) {
    case 0:
        // If ceiling in stasis, do nothing
        break;

    case 1:
        // Ceiling is moving up
        res = p.moveCeilingPlane(
            ceiling->sector, ceiling->speed, ceiling->topheight, NO_CRUSH, ceiling->direction, false);

        // if not silent, make moving sound
        if (!(p.m_levelTime & 7) && !ceiling->silent) {
            m_game->startSectorSound(ceiling->sector, m_game->m_sfxStnmov, 8);
        }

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
                m_game->m_dirtyOtherSectors.insert(ceiling->sector);
                p.removeActiveCeiling(ceiling);
                break;

            // crushers reverse direction at the top
            case silentCrushAndRaise:
                m_game->startSectorSound(ceiling->sector, sfx_pstop);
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
                if (ceiling->silent == 1) m_game->startSectorSound(ceiling->sector, sfx_pstop);
                break;

            default:
                if (m_game->m_mapFormat->zdoom) p.removeActiveCeiling(ceiling);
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
        if (!(p.m_levelTime & 7) && !ceiling->silent) {
            m_game->startSectorSound(ceiling->sector, m_game->m_sfxStnmov, 8);
        }

        // handle reaching destination height
        if (res == pastdest) {
            switch (ceiling->type) {
            // 02/09/98 jff change slow crushers' speed back to normal
            // start back up
            case genSilentCrusher:
            case genCrusher:
                if (ceiling->oldspeed < CEILSPEED * 3) ceiling->speed = ceiling->oldspeed;
                ceiling->direction = 1; //jff 2/22/98 make it go back up!
                break;

            // make platform stop at bottom of all crusher strokes
            // except generalized ones, reset speed, start back up
            case silentCrushAndRaise:
                m_game->startSectorSound(ceiling->sector, sfx_pstop);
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
                m_game->m_dirtyOtherSectors.insert(ceiling->sector);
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
                if (ceiling->silent == 1) m_game->startSectorSound(ceiling->sector, sfx_pstop);
                break;

            default:
                if (m_game->m_mapFormat->zdoom) p.removeActiveCeiling(ceiling);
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
                    if (ceiling->oldspeed < CEILSPEED * 3) ceiling->speed = CEILSPEED / 8;
                    break;
                case silentCrushAndRaise:
                case crushAndRaise:
                case lowerAndCrush:
                    ceiling->speed = CEILSPEED / 8;
                    break;

                case ceilCrushAndRaise:
                case ceilLowerAndCrush:
                    if (ceiling->crushmode == crushSlowdown) ceiling->speed = FRACUNIT / 8;
                    break;

                default:
                    break;
                }
            }
        }
        break;
    }
}

constexpr int SCROLL_SHIFT = 5;
constexpr int CARRYFACTOR = (FRACUNIT * .09375);

void DoomMapFormat::spawnScroller(Linedef* l, int i) {
    auto& p = m_game->m_playManager;
    auto& map = m_game->m_map;

    Fixed dx = l->dx >> SCROLL_SHIFT; // direction and speed of scrolling
    Fixed dy = l->dy >> SCROLL_SHIFT;
    int control = -1, accel = 0; // no control sector or acceleration
    int special = l->special;

    if (m_game->hasDemoCompatibility() && special != 48) return; //e6y

    // killough 3/7/98: Types 245-249 are same as 250-254 except that the
    // first side's sector's heights cause scrolling when they change, and
    // this linedef controls the direction and speed of the scrolling. The
    // most complicated linedef since donuts, but powerful :)
    //
    // killough 3/15/98: Add acceleration. Types 214-218 are the same but
    // are accelerative.

    if (special >= 245 && special <= 249) // displacement scrollers
    {
        special += 250 - 245;
        control = map.m_sidedefs[l->sidenum[0]].sector->m_sectorIndex;
    } else if (special >= 214 && special <= 218) // accelerative scrollers
    {
        accel = 1;
        special += 250 - 214;
        control = map.m_sidedefs[l->sidenum[0]].sector->m_sectorIndex;
    }

    switch (special) {
        int side;

    case 250: // scroll effect ceiling
        for (Sector* sector : map.getSectorsForTag(l->special_args[0])) {
            p.addControlCeilingScroller(-dx, dy, control, sector->m_sectorIndex, accel, 0);
        }
        break;

    case 251: // scroll effect floor
    case 253: // scroll and carry objects on floor
        for (Sector* sector : map.getSectorsForTag(l->special_args[0])) {
            p.addControlFloorScroller(-dx, dy, control, sector->m_sectorIndex, accel, 0);
        }
        if (special != 253) break;
        // fallthrough

    case 252: // carry objects on floor
        dx = Fixed::mul(dx, CARRYFACTOR);
        dy = Fixed::mul(dy, CARRYFACTOR);
        for (Sector* sector : map.getSectorsForTag(l->special_args[0])) {
            p.addControlFloorCarryScroller(dx, dy, control, sector->m_sectorIndex, accel, 0);
        }
        break;

        // killough 3/1/98: scroll wall according to linedef
        // (same direction and speed as scrolling floors)
    case 254:
        for (Linedef* line : map.getLinesForTag(l->special_args[0])) {
            if (line != l) p.addWallScroller(dx, dy, line, control, accel);
        }
        break;

    case 255: // killough 3/2/98: scroll according to sidedef offsets
        side = map.m_linedefs[i].sidenum[0];
        p.addSideScroller(-map.m_sidedefs[side].textureoffset, map.m_sidedefs[side].rowoffset, side, 0);
        break;

    case 1024: // special 255 with tag control
    case 1025:
    case 1026:
        if (l->special_args[0] == 0) {
            utils::abort(std::format("Line {} is missing a tag!", i));
        }

        if (special > 1024) control = map.m_sidedefs[l->sidenum[0]].sector->m_sectorIndex;

        if (special == 1026) accel = 1;

        side = map.m_linedefs[i].sidenum[0];
        dx = -map.m_sidedefs[side].textureoffset / 8;
        dy = map.m_sidedefs[side].rowoffset / 8;
        for (Linedef* line : map.getLinesForTag(l->special_args[0])) {
            if (line != l) p.addControlSideScroller(dx, dy, control, line->sidenum[0], accel, 0);
        }

        break;

    case 48: // scroll first side
        p.addSideScroller(FRACUNIT, 0, map.m_linedefs[i].sidenum[0], 0);
        break;

    case 85: // jff 1/30/98 2-way scroll
        p.addSideScroller(-FRACUNIT, 0, map.m_linedefs[i].sidenum[0], 0);
        break;
    }
}

int DoomMapFormat::evTeleport(short tid, int tag, Linedef* line, int side, Mobj* thing, int flags) {
    if (side || thing->flags & MF_MISSILE) return 0;

    Mobj* m;
    if ((m = m_game->m_playManager.teleportDestination(tid, tag)) != nullptr) {
        return m_game->m_playManager.teleportToDestination(m, line, thing, flags);
    }

    return 0;
}

void DoomMapFormat::spawnExtra(Linedef* l, int i) {
    auto& map = m_game->m_map;
    int sec;

    switch (l->special) {
    // killough 3/7/98:
    // support for drawn heights coming from different sector
    case 242:
        sec = map.m_sidedefs[l->sidenum[0]].sector->m_sectorIndex;
        for (Sector* s : map.getSectorsForTag(map.m_linedefs[i].special_args[0])) {
            s->heightsec = sec;
            map.m_sectors[sec].m_heightUsers.push_back(s);
        }
        break;

    // killough 3/16/98: Add support for setting
    // floor lighting independently (e.g. lava)
    case 213:
        sec = map.m_sidedefs[l->sidenum[0]].sector->m_sectorIndex;
        for (Sector* s : map.getSectorsForTag(map.m_linedefs[i].special_args[0])) s->floorlightsec = sec;
        break;

    // killough 4/11/98: Add support for setting
    // ceiling lighting independently
    case 261:
        sec = map.m_sidedefs[l->sidenum[0]].sector->m_sectorIndex;
        for (Sector* s : map.getSectorsForTag(map.m_linedefs[i].special_args[0])) s->ceilinglightsec = sec;
        break;

        // killough 10/98:
        //
        // Support for sky textures being transferred from sidedefs.
        // Allows scrolling and other effects (but if scrolling is
        // used, then the same sector tag needs to be used for the
        // sky sector, the sky-transfer linedef, and the scroll-effect
        // linedef). Still requires user to use F_SKY1 for the floor
        // or ceiling texture, to distinguish floor and ceiling sky.

    case 271: // Regular sky
    case 272: // Same, only flipped
        for (Sector* s : map.getSectorsForTag(map.m_linedefs[i].special_args[0])) {
            s->floorsky = i | PL_SKYFLAT_LINE;
            s->ceilingsky = i | PL_SKYFLAT_LINE;
        }
        break;
    }
}

void DoomMapFormat::initSectorSpecial(Sector* sector, int i) {
    auto& p = m_game->m_playManager;

    if (sector->special & SECRET_MASK) //jff 3/15/98 count extended
        p.addSectorSecret(sector);

    if (sector->special & FRICTION_MASK) sector->flags |= SECF_FRICTION;

    if (sector->special & PUSH_MASK) sector->flags |= SECF_PUSH;

    switch ((m_game->hasDemoCompatibility() && !m_game->m_prboomComp[PC_TRUNCATED_SECTOR_SPECIALS].state)
                ? sector->special
                : sector->special & 31) {
    case 1:
        // random off
        p.spawnLightFlash(sector);
        break;

    case 2:
        // strobe fast
        p.spawnStrobeFlash(sector, FASTDARK, 0);
        break;

    case 3:
        // strobe slow
        p.spawnStrobeFlash(sector, SLOWDARK, 0);
        break;

    case 4:
        // strobe fast/death slime
        p.spawnStrobeFlash(sector, FASTDARK, 0);
        if (m_game->isHeretic())
            sector->special = 4;
        else
            sector->special |= 3 << DAMAGE_SHIFT; //jff 3/14/98 put damage bits in
        break;

    case 8:
        // glowing light
        p.spawnGlowingLight(sector);
        break;
    case 9:
        // secret sector
        if (sector->special < 32) //jff 3/14/98 bits don't count unless not
            p.addSectorSecret(sector);
        break;

    case 10:
        // door close in 30 seconds
        p.spawnDoorCloseIn30(sector);
        break;

    case 12:
        // sync strobe slow
        p.spawnStrobeFlash(sector, SLOWDARK, 1);
        break;

    case 13:
        // sync strobe fast
        p.spawnStrobeFlash(sector, FASTDARK, 1);
        break;

    case 14:
        // door raise in 5 minutes
        p.spawnDoorRaiseIn5Mins(sector);
        break;

    case 17:
        // fire flickering
        p.spawnFireFlicker(sector);
        break;
    }
}

static void applyGeneralizedSectorDamage(Player* player, int bits) {
    switch (bits & 3) {
    case 0:
        break;
    case 1:
        player->applySectorDamage(5, 0);
        break;
    case 2:
        player->applySectorDamage(10, 0);
        break;
    case 3:
        player->applySectorDamage(20, 5);
        break;
    }
}

void DoomMapFormat::playerInSpecialSector(Player* player, Sector* sector) {
    //jff add if to handle old vs generalized types
    if (sector->special < 32) // regular sector specials
    {
        switch (sector->special) {
        case 5:
            player->applySectorDamage(10, 0);
            break;
        case 7:
            player->applySectorDamage(5, 0);
            break;
        case 16:
        case 4:
            player->applySectorDamage(20, 5);
            break;
        case 9:
            sector->collectSecretVanilla(player);
            break;
        case 11:
            player->applySectorDamageEndLevel();
            break;
        default:
            break;
        }
    } else //jff 3/14/98 handle extended sector damage
    {
        if (m_game->isMBF21() && sector->special & DEATH_MASK) {
            int i;

            switch ((sector->special & DAMAGE_MASK) >> DAMAGE_SHIFT) {
            case 0:
                if (!player->powers[pw_invulnerability] && !player->powers[pw_ironfeet])
                    player->mo->dealDamage(nullptr, nullptr, 10000);
                break;
            case 1:
                player->mo->dealDamage(nullptr, nullptr, 10000);
                break;
            case 2:
                for (auto& info : m_game->m_playerInfo)
                    if (info.m_inGame) player->mo->dealDamage(nullptr, nullptr, 10000);
                m_game->exitLevel(0);
                break;
            case 3:
                for (auto& info : m_game->m_playerInfo)
                    if (info.m_inGame) player->mo->dealDamage(nullptr, nullptr, 10000);
                m_game->secretExitLevel(0);
                break;
            }
        } else {
            applyGeneralizedSectorDamage(player, (sector->special & DAMAGE_MASK) >> DAMAGE_SHIFT);
        }
    }

    if (sector->flags & SECF_SECRET) {
        sector->collectSecretBoom(player);
    }
}

void DoomMapFormat::postProcessSidedefSpecial(Sidedef* sd, const std::string& midtex) {
    switch (sd->special) {
    case 260: {
        if (midtex != "TRANMAP" && WadManager::get()->getLumpSize(midtex) == 65536) {
            sd->special = 0;
            sd->midtexture = {};
        } else {
            sd->special = 0;
        }
        break;
    }
    }
}

void DoomMapFormat::postProcessLineSpecial(Linedef* ld, Map& map) {
    if (ld->special != 260) return;

    int tmap = map.m_sidedefs[ld->sidenum[0]].special; // translucency from sidedef

    if (!ld->special_args[0]) {
        ld->alpha = 0.66f;
    } else {
        for (Linedef* l : map.getLinesForTag(ld->special_args[0])) {
            l->alpha = 0.66f;
        }
    }
}

void MapFormat::applySectorFriction(int tag, int value, bool useThinker) {
    int friction = (0x1EB8 * value) / 0x80 + 0xD000;

    // The following check might seem odd. At the time of movement,
    // the move distance is multiplied by 'friction/0x10000', so a
    // higher friction value actually means 'less friction'.

    int movefactor;
    if (friction > ORIG_FRICTION) // ice
        movefactor = ((0x10092 - friction) * (0x70)) / 0x158;
    else
        movefactor = ((friction - 0xDB34) * (0xA)) / 0x80;

    if (m_game->hasMBFFeatures()) { // killough 8/28/98: prevent odd situations
        if (friction > FRACUNIT) friction = FRACUNIT;
        if (friction < 0) friction = 0;
        if (movefactor < 32) movefactor = 32;
    }

    for (Sector* sec : m_game->m_map.getSectorsForTag(tag)) {
        // killough 8/28/98:
        //
        // Instead of spawning thinkers, which are slow and expensive,
        // modify the sector's own friction values. Friction should be
        // a property of sectors, not objects which reside inside them.
        // Original code scanned every object in every friction sector
        // on every tic, adjusting its friction, putting unnecessary
        // drag on CPU. New code adjusts friction of sector only once
        // at level startup, and then uses this friction value.

        //e6y: boom's friction code for boom compatibility
        if (useThinker) {
            auto f = std::make_shared<Friction>(m_game);
            f->friction = friction;
            f->movefactor = movefactor;
            f->affectee = sec->m_sectorIndex;
            m_game->m_playManager.addThinker(f);
        }

        sec->friction = friction;
        sec->movefactor = movefactor;
    }
}

void DoomMapFormat::spawnFriction(Linedef* l) {
    if (l->special == 223) {
        int value = approxDistance(l->dx, l->dy) >> FRACBITS;
        bool useThinker = !m_game->hasDemoCompatibility() && !m_game->hasMBFFeatures() &&
            !m_game->m_prboomComp[PC_PRBOOM_FRICTION].state;

        applySectorFriction(l->special_args[0], value, useThinker);
    }
}

void MapFormat::addPusher(int type, int xMag, int yMag, Mobj* source, int affectee) {
    auto p = std::make_shared<Pusher>(m_game);
    p->source = Mobj::ref(source);
    p->type = static_cast<Pusher::Type>(type);
    p->x_mag = xMag >> FRACBITS;
    p->y_mag = yMag >> FRACBITS;
    p->magnitude = approxDistance(p->x_mag, p->y_mag);
    if (source) // point source exist?
    {
        p->radius = (p->magnitude) << (FRACBITS + 1); // where force goes to zero
        p->x = p->source->x;
        p->y = p->source->y;
    }
    p->affectee = affectee;
    m_game->m_playManager.addThinker(p);
}

/////////////////////////////
//
// P_GetPushThing() returns a pointer to an MT_PUSH or MT_PULL thing,
// NULL otherwise.

static Mobj* getPushThing(Sector* sec) {
    Mobj* thing = sec->thinglist;
    while (thing) {
        switch (thing->type) {
        case MT_PUSH:
        case MT_PULL:
            return thing;
        default:
            break;
        }
        thing = thing->snext;
    }
    return nullptr;
}

void DoomMapFormat::spawnPusher(Linedef* l) {
    switch (l->special) {
    case 224: // wind
        for (Sector* sec : m_game->m_map.getSectorsForTag(l->special_args[0])) {
            addPusher(static_cast<int>(Pusher::Type::p_wind), l->dx, l->dy, NULL, sec->m_sectorIndex);
        }
        break;
    case 225: // current
        for (Sector* sec : m_game->m_map.getSectorsForTag(l->special_args[0])) {
            addPusher(static_cast<int>(Pusher::Type::p_current), l->dx, l->dy, NULL, sec->m_sectorIndex);
        }
        break;
    case 226: // push/pull
        for (Sector* sec : m_game->m_map.getSectorsForTag(l->special_args[0])) {
            Mobj* thing = getPushThing(sec);
            if (thing) // No MT_P* means no effect
                addPusher(static_cast<int>(Pusher::Type::p_push), l->dx, l->dy, thing, sec->m_sectorIndex);
        }
        break;
    }
}

MapFormat::DoorType MapFormat::doorType(const Linedef& line) {
    int special = line.special;

    if (this->zdoom) {
        int lock;

        if (special == 13)
            lock = line.special_args[3];
        else
            lock = line.locknumber;

        switch (lock) {
        case zk_none:
            return door_type_none;
        case zk_red_card:
        case zk_red_skull:
        case zk_red:
        case zk_redx:
            return door_type_red;
        case zk_blue_card:
        case zk_blue_skull:
        case zk_blue:
        case zk_bluex:
            return door_type_blue;
        case zk_yellow_card:
        case zk_yellow_skull:
        case zk_yellow:
        case zk_yellowx:
            return door_type_yellow;
        default:
            return door_type_unknown;
        }
    }

    if (this->hexen) {
        if (special == 13 || special == 83) return door_type_unknown;

        return door_type_none;
    }

    if (m_game->isHeretic() && special > 34) return door_type_none;

    if (GenLockedBase <= special && special < GenDoorBase) {
        special -= GenLockedBase;
        special = (special & LockedKey) >> LockedKeyShift;
        if (!special || special == 7)
            return door_type_multiple;
        else
            return static_cast<MapFormat::DoorType>((special - 1) % 3);
    }

    switch (special) {
    case 26:
    case 32:
    case 99:
    case 133:
        return door_type_blue;
    case 27:
    case 34:
    case 136:
    case 137:
        return door_type_yellow;
    case 28:
    case 33:
    case 134:
    case 135:
        return door_type_red;
    default:
        return door_type_none;
    }
}

bool MapFormat::isExitLine(const Linedef& line) {
    int special = line.special;

    if (this->hexen) return special == 74 || special == 75;

    return special == 11 || special == 52 || special == 197;
}

bool MapFormat::isSecretExitLine(const Linedef& line) {
    if (this->hexen) return false;

    int special = line.special;
    return special == 51 || special == 124 || special == 198;
}

bool MapFormat::isDeathExitLine(const Linedef& line) {
    if (m_game->isRaven()) return false;

    const Sector* sec = line.frontsector;

    if (sec->special < 32) {
        return (sec->special == 11);
    } else if (m_game->isMBF21() && sec->special & DEATH_MASK) {
        const int i = (sec->special & DAMAGE_MASK) >> DAMAGE_SHIFT;

        return (i == 2);
    }

    return false;
}

bool MapFormat::isDeathSecretExitLine(const Linedef& line) {
    if (m_game->isRaven()) return false;

    const Sector* sec = line.frontsector;

    if (sec->special < 32) {
        return (sec->special == 11);
    } else if (m_game->isMBF21() && sec->special & DEATH_MASK) {
        const int i = (sec->special & DAMAGE_MASK) >> DAMAGE_SHIFT;

        return (i == 3);
    }

    return false;
}

}