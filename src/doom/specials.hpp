#pragma once

#include "doom/defs.hpp"
#include "doom/fixed.hpp"
#include "doom/map_types.hpp"
#include "wm_types.hpp"

namespace doom {

//      Define values for map objects
constexpr int MO_TELEPORTMAN = 14;

// p_floor

constexpr int ELEVATORSPEED = (FRACUNIT * 4);
constexpr int FLOORSPEED = FRACUNIT;

// p_ceilng

constexpr int CEILSPEED = FRACUNIT;
constexpr int CEILWAIT = 150;

// p_doors

constexpr int VDOORSPEED = (FRACUNIT * 2);
constexpr int VDOORWAIT = 150;

// p_plats

constexpr int PLATWAIT = 3;
constexpr int PLATSPEED = FRACUNIT;

// p_switch

// 4 players, 4 buttons each at once, max.
constexpr int MAXBUTTONS = 16;

// 1 second, in ticks.
constexpr int BUTTONTIME = TICRATE;

// p_lights

constexpr int GLOWSPEED = 8;
constexpr int STROBEBRIGHT = 5;
constexpr int FASTDARK = 15;
constexpr int SLOWDARK = 35;

//jff 3/14/98 add bits and shifts for generalized sector types

constexpr int DAMAGE_MASK = 0x60;
constexpr int DAMAGE_SHIFT = 5;
constexpr int SECRET_MASK = 0x80;
constexpr int SECRET_SHIFT = 7;
constexpr int FRICTION_MASK = 0x100;
constexpr int FRICTION_SHIFT = 8;
constexpr int PUSH_MASK = 0x200;
constexpr int PUSH_SHIFT = 9;

// reserved by boom spec - not implemented?
// bit 10: suppress all sounds within the sector
// bit 11: disable any sounds due to floor or ceiling motion by the sector

// mbf21
constexpr int DEATH_MASK = 0x1000; // bit 12
constexpr int KILL_MONSTERS_MASK = 0x2000; // bit 13

//jff 02/04/98 Define masks, shifts, for fields in
// generalized linedef types

constexpr int GenEnd = 0x8000;
constexpr int GenFloorBase = 0x6000;
constexpr int GenCeilingBase = 0x4000;
constexpr int GenDoorBase = 0x3c00;
constexpr int GenLockedBase = 0x3800;
constexpr int GenLiftBase = 0x3400;
constexpr int GenStairsBase = 0x3000;
constexpr int GenCrusherBase = 0x2F80;

constexpr int TriggerType = 0x0007;
constexpr int TriggerTypeShift = 0;

// define masks and shifts for the floor type fields

constexpr int FloorCrush = 0x1000;
constexpr int FloorChange = 0x0c00;
constexpr int FloorTarget = 0x0380;
constexpr int FloorDirection = 0x0040;
constexpr int FloorModel = 0x0020;
constexpr int FloorSpeed = 0x0018;

constexpr int FloorCrushShift = 12;
constexpr int FloorChangeShift = 10;
constexpr int FloorTargetShift = 7;
constexpr int FloorDirectionShift = 6;
constexpr int FloorModelShift = 5;
constexpr int FloorSpeedShift = 3;

// define masks and shifts for the ceiling type fields

constexpr int CeilingCrush = 0x1000;
constexpr int CeilingChange = 0x0c00;
constexpr int CeilingTarget = 0x0380;
constexpr int CeilingDirection = 0x0040;
constexpr int CeilingModel = 0x0020;
constexpr int CeilingSpeed = 0x0018;

constexpr int CeilingCrushShift = 12;
constexpr int CeilingChangeShift = 10;
constexpr int CeilingTargetShift = 7;
constexpr int CeilingDirectionShift = 6;
constexpr int CeilingModelShift = 5;
constexpr int CeilingSpeedShift = 3;

// define masks and shifts for the lift type fields

constexpr int LiftTarget = 0x0300;
constexpr int LiftDelay = 0x00c0;
constexpr int LiftMonster = 0x0020;
constexpr int LiftSpeed = 0x0018;

constexpr int LiftTargetShift = 8;
constexpr int LiftDelayShift = 6;
constexpr int LiftMonsterShift = 5;
constexpr int LiftSpeedShift = 3;

// define masks and shifts for the stairs type fields

constexpr int StairIgnore = 0x0200;
constexpr int StairDirection = 0x0100;
constexpr int StairStep = 0x00c0;
constexpr int StairMonster = 0x0020;
constexpr int StairSpeed = 0x0018;

constexpr int StairIgnoreShift = 9;
constexpr int StairDirectionShift = 8;
constexpr int StairStepShift = 6;
constexpr int StairMonsterShift = 5;
constexpr int StairSpeedShift = 3;

// define masks and shifts for the crusher type fields

constexpr int CrusherSilent = 0x0040;
constexpr int CrusherMonster = 0x0020;
constexpr int CrusherSpeed = 0x0018;

constexpr int CrusherSilentShift = 6;
constexpr int CrusherMonsterShift = 5;
constexpr int CrusherSpeedShift = 3;

// define masks and shifts for the door type fields

constexpr int DoorDelay = 0x0300;
constexpr int DoorMonster = 0x0080;
constexpr int DoorKind = 0x0060;
constexpr int DoorSpeed = 0x0018;

constexpr int DoorDelayShift = 8;
constexpr int DoorMonsterShift = 7;
constexpr int DoorKindShift = 5;
constexpr int DoorSpeedShift = 3;

// define masks and shifts for the locked door type fields

constexpr int LockedNKeys = 0x0200;
constexpr int LockedKey = 0x01c0;
constexpr int LockedKind = 0x0020;
constexpr int LockedSpeed = 0x0018;

constexpr int LockedNKeysShift = 9;
constexpr int LockedKeyShift = 6;
constexpr int LockedKindShift = 5;
constexpr int LockedSpeedShift = 3;

enum DoorType {
    normal,
    close30ThenOpen,
    closeDoor,
    openDoor,
    waitRaiseDoor,
    waitCloseDoor,
    blazeRaise,
    blazeOpen,
    blazeClose,

    //jff 02/05/98 add generalize door types
    genRaise,
    genBlazeRaise,
    genOpen,
    genBlazeOpen,
    genClose,
    genBlazeClose,
    genCdO,
    genBlazeCdO,

    // heretic
    vld_normal,
    vld_normal_turbo,
    vld_close30ThenOpen,
    vld_close,
    vld_open,
    vld_raiseIn5Mins,

    // hexen - can probably be merged
    DREV_NORMAL,
    DREV_CLOSE30THENOPEN,
    DREV_CLOSE,
    DREV_OPEN,
    DREV_RAISEIN5MINS,
};

enum PlatStatus { up, down, waiting, in_stasis };
enum PlatType {
    perpetualRaise,
    downWaitUpStay,
    raiseAndChange,
    raiseToNearestAndChange,
    blazeDWUS,
    genLift, //jff added to support generalized Plat types
    genPerpetual,
    toggleUpDn, //jff 3/14/98 added to support instant toggle type

    // hexen - can probably be merged
    PLAT_PERPETUALRAISE,
    PLAT_DOWNWAITUPSTAY,
    PLAT_DOWNBYVALUEWAITUPSTAY,
    PLAT_UPWAITDOWNSTAY,
    PLAT_UPBYVALUEWAITDOWNSTAY,

    // zdoom
    platPerpetualRaise,
    platDownWaitUpStay,
    platDownWaitUpStayStone,
    platDownByValue,
    platUpByValue,
    platUpWaitDownStay,
    platUpNearestWaitDownStay,
    platRaiseAndStay,
    platRaiseAndStayLockout,
    platUpByValueStay,
    platToggle,
    platDownToNearestFloor,
    platDownToLowestCeiling,
};

// texture type enum
enum ButtonWhere {
    top,
    middle,
    bottom

};

// crush check returns
enum PlaneMoveResult { ok, crushed, pastdest };

class Linedef;

struct Button {
    Linedef* m_line = nullptr;
    ButtonWhere m_where;
    LumpTexture* m_switchIdx = nullptr;
    int m_timer = 0;
    DegenMobj* m_soundOrg = nullptr;
};

struct NewSpecial {
    void copySpecial(Sector& sector) {
        special = sector.special;
        damage = sector.damage;
        flags &= ~SECF_TRANSFERMASK;
        flags |= sector.flags & SECF_TRANSFERMASK;
    }

    void resetSpecial() {
        special = 0;
        damage = {0};
        flags &= ~SECF_TRANSFERMASK;
    }

    short special = 0;
    unsigned int flags = 0;
    Damage damage;
};

enum FloorMoveType {
    // lower floor to highest surrounding floor
    lowerFloor,

    // lower floor to lowest surrounding floor
    lowerFloorToLowest,

    // lower floor to highest surrounding floor VERY FAST
    turboLower,

    // raise floor to lowest surrounding CEILING
    raiseFloor,

    // raise floor to next highest surrounding floor
    raiseFloorToNearest,

    //jff 02/03/98 lower floor to next lowest neighbor
    lowerFloorToNearest,

    //jff 02/03/98 lower floor 24 absolute
    lowerFloor24,

    //jff 02/03/98 lower floor 32 absolute
    lowerFloor32Turbo,

    // raise floor to shortest height texture around it
    raiseToTexture,

    // lower floor to lowest surrounding floor
    //  and change floorpic
    lowerAndChange,

    raiseFloor24,

    //jff 02/03/98 raise floor 32 absolute
    raiseFloor32Turbo,

    raiseFloor24AndChange,
    raiseFloorCrush,

    // raise to next highest floor, turbo-speed
    raiseFloorTurbo,
    donutRaise,
    raiseFloor512,

    //jff 02/04/98  add types for generalized floor mover
    genFloor,
    genFloorChg,
    genFloorChg0,
    genFloorChgT,

    //new types for stair builders
    buildStair,
    genBuildStair,

    // hexen
    FLEV_LOWERFLOOR, // lower floor to highest surrounding floor
    FLEV_LOWERFLOORTOLOWEST, // lower floor to lowest surrounding floor
    FLEV_LOWERFLOORBYVALUE,
    FLEV_RAISEFLOOR, // raise floor to lowest surrounding CEILING
    FLEV_RAISEFLOORTONEAREST, // raise floor to next highest surrounding floor
    FLEV_RAISEFLOORBYVALUE,
    FLEV_RAISEFLOORCRUSH,
    FLEV_RAISEBUILDSTEP, // One step of a staircase
    FLEV_RAISEBYVALUETIMES8,
    FLEV_LOWERBYVALUETIMES8,
    FLEV_LOWERTIMES8INSTANT,
    FLEV_RAISETIMES8INSTANT,
    FLEV_MOVETOVALUETIMES8,

    // zdoom
    floorLowerByValue,
    floorLowerToLowest,
    floorLowerToHighest,
    floorLowerToNearest,
    floorRaiseByValue,
    floorRaiseToHighest,
    floorRaiseToNearest,
    floorRaiseToLowest,
    floorRaiseAndCrush,
    floorRaiseAndCrushDoom,
    floorLowerInstant,
    floorRaiseInstant,
    floorLowerToCeiling,
    floorMoveToValue,
    floorRaiseToLowestCeiling,
    floorLowerToLowestCeiling,
    floorRaiseByTexture,
    floorLowerByTexture,
    floorRaiseToCeiling,
    floorRaiseAndChange,
    floorLowerAndChange,

    floorBuildStair,
    floorWaitStair,
    floorResetStair,
};

enum CeilingType {
    lowerToFloor,
    raiseToHighest,
    lowerToLowest,
    lowerToMaxFloor,
    lowerAndCrush,
    crushAndRaise,
    fastCrushAndRaise,
    silentCrushAndRaise,

    //jff 02/04/98 add types for generalized ceiling mover
    genCeiling,
    genCeilingChg,
    genCeilingChg0,
    genCeilingChgT,

    //jff 02/05/98 add types for generalized ceiling mover
    genCrusher,
    genSilentCrusher,

    // hexen - can probably be merged
    CLEV_LOWERTOFLOOR,
    CLEV_RAISETOHIGHEST,
    CLEV_LOWERANDCRUSH,
    CLEV_CRUSHANDRAISE,
    CLEV_LOWERBYVALUE,
    CLEV_RAISEBYVALUE,
    CLEV_CRUSHRAISEANDSTAY,
    CLEV_MOVETOVALUETIMES8,

    // zdoom
    ceilLowerByValue,
    ceilRaiseByValue,
    ceilMoveToValue,
    ceilLowerToHighestFloor,
    ceilLowerInstant,
    ceilRaiseInstant,
    ceilCrushAndRaise,
    ceilLowerAndCrush,
    ceil_placeholder,
    ceilCrushRaiseAndStay,
    ceilRaiseToNearest,
    ceilLowerToLowest,
    ceilLowerToFloor,
    ceilRaiseToHighest,
    ceilLowerToHighest,
    ceilRaiseToLowest,
    ceilLowerToNearest,
    ceilRaiseToHighestFloor,
    ceilRaiseToFloor,
    ceilRaiseByTexture,
    ceilLowerByTexture,
};

enum CrushMode {
    crushDoom = 0,
    crushHexen = 1,
    crushSlowdown = 2,
};

enum TriggerKind {
    WalkOnce,
    WalkMany,
    SwitchOnce,
    SwitchMany,
    GunOnce,
    GunMany,
    PushOnce,
    PushMany,
};

enum MotionSpeed {
    SpeedSlow,
    SpeedNormal,
    SpeedFast,
    SpeedTurbo,
};

enum FloorTarget {
    FtoHnF,
    FtoLnF,
    FtoNnF,
    FtoLnC,
    FtoC,
    FbyST,
    Fby24,
    Fby32,
};

enum FloorChange {
    FNoChg,
    FChgZero,
    FChgTxt,
    FChgTyp,
};

enum CeilingTarget {
    CtoHnC,
    CtoLnC,
    CtoNnC,
    CtoHnF,
    CtoF,
    CbyST,
    Cby24,
    Cby32,
};

// define names for the Changer Type field of the general ceiling

enum CeilingChange {
    CNoChg,
    CChgZero,
    CChgTxt,
    CChgTyp,
};

// define names for the Change Model field of the general ceiling

enum CeilingModel {
    CTriggerModel,
    CNumericModel,
};

// define names for the Target field of the general lift

enum LiftTarget {
    F2LnF,
    F2NnF,
    F2LnC,
    LnF2HnF,
};

// define names for the door Kind field of the general ceiling

enum DoorKind {
    OdCDoor,
    ODoor,
    CdODoor,
    CDoor,
};

// define names for the locked door Kind field of the general ceiling

enum KeyKind {
    AnyKey,
    RCard,
    BCard,
    YCard,
    RSkull,
    BSkull,
    YSkull,
    AllKeys,
};

enum StairType {
    build8, // slowly build by 8
    turbo16, // quickly build by 16

    // heretic
    heretic_build8,
    heretic_turbo16,

    // zdoom
    stairBuildDown,
    stairBuildUp,
};

constexpr int STAIR_USE_SPECIALS = 1;
constexpr int STAIR_SYNC = 2;
constexpr int STAIR_CRUSH = 4;

enum ElevatorType {
    elevateUp,
    elevateDown,
    elevateCurrent,

    // zdoom
    elevateLower,
    elevateRaise,
};

//jff 3/15/98 pure texture/type change for better generalized support
enum TextureChange {
    trigChangeOnly,
    numChangeOnly,
};

constexpr int NO_CRUSH = -1;
constexpr int DOOM_CRUSH = 10;
constexpr int TELF_DESTFOG = 0x01;
constexpr int TELF_SOURCEFOG = 0x02;
constexpr int TELF_KEEPORIENTATION = 0x04;
constexpr int TELF_KEEPVELOCITY = 0x08;
constexpr int TELF_KEEPHEIGHT = 0x10;
constexpr int TELF_ROTATEBOOM = 0x20;
constexpr int TELF_ROTATEBOOMINVERSE = 0x40;
constexpr int TELF_VANILLA = (TELF_SOURCEFOG | TELF_DESTFOG);
constexpr int TELF_SILENT = (TELF_KEEPORIENTATION | TELF_ROTATEBOOM | TELF_KEEPHEIGHT);

constexpr int PL_SKYFLAT_LINE = (0x80000000);
constexpr int PL_SKYFLAT_SECTOR = (0x40000000);
constexpr int PL_SKYFLAT = (PL_SKYFLAT_LINE | PL_SKYFLAT_SECTOR);

enum ZDoomSectorSpecial {
    zs_light_phased = 1,
    zs_light_sequence_start = 2,
    zs_light_sequence_special1 = 3,
    zs_light_sequence_special2 = 4,

    zs_stairs_special1 = 26,
    zs_stairs_special2 = 27,

    zs_wind_east_weak = 40,
    zs_wind_east_medium = 41,
    zs_wind_east_strong = 42,
    zs_wind_north_weak = 43,
    zs_wind_north_medium = 44,
    zs_wind_north_strong = 45,
    zs_wind_south_weak = 46,
    zs_wind_south_medium = 47,
    zs_wind_south_strong = 48,
    zs_wind_west_weak = 49,
    zs_wind_west_medium = 50,
    zs_wind_west_strong = 51,

    zs_d_light_flicker = 65,
    zs_d_light_strobe_fast = 66,
    zs_d_light_strobe_slow = 67,
    zs_d_light_strobe_hurt = 68,
    zs_d_damage_hellslime = 69,

    zs_d_damage_nukage = 71,
    zs_d_light_glow = 72,

    zs_d_sector_door_close_in_30 = 74,
    zs_d_damage_end = 75,
    zs_d_light_strobe_slow_sync = 76,
    zs_d_light_strobe_fast_sync = 77,
    zs_d_sector_door_raise_in_5_mins = 78,
    zs_d_friction_low = 79,
    zs_d_damage_super_hellslime = 80,
    zs_d_light_fire_flicker = 81,
    zs_d_damage_lava_wimpy = 82,
    zs_d_damage_lava_hefty = 83,
    zs_d_scroll_east_lava_damage = 84,
    zs_h_damage_sludge = 85,

    zs_sector_outside = 87,

    zs_s_light_strobe_hurt = 104,
    zs_s_damage_hellslime = 105,

    zs_damage_instant_death = 115,
    zs_s_damage_super_hellslime = 116,

    zs_scroll_strife_current = 118,

    zs_sector_hidden = 195,
    zs_sector_heal = 196,
    zs_light_outdoor_lightning = 197,
    zs_light_indoor_lightning1 = 198,
    zs_light_indoor_lightning2 = 199,
    zs_sky2 = 200,

    // hexen-type scrollers
    zs_scroll_north_slow = 201,
    zs_scroll_north_medium = 202,
    zs_scroll_north_fast = 203,
    zs_scroll_east_slow = 204,
    zs_scroll_east_medium = 205,
    zs_scroll_east_fast = 206,
    zs_scroll_south_slow = 207,
    zs_scroll_south_medium = 208,
    zs_scroll_south_fast = 209,
    zs_scroll_west_slow = 210,
    zs_scroll_west_medium = 211,
    zs_scroll_west_fast = 212,
    zs_scroll_northwest_slow = 213,
    zs_scroll_northwest_medium = 214,
    zs_scroll_northwest_fast = 215,
    zs_scroll_northeast_slow = 216,
    zs_scroll_northeast_medium = 217,
    zs_scroll_northeast_fast = 218,
    zs_scroll_southeast_slow = 219,
    zs_scroll_southeast_medium = 220,
    zs_scroll_southeast_fast = 221,
    zs_scroll_southwest_slow = 222,
    zs_scroll_southwest_medium = 223,
    zs_scroll_southwest_fast = 224,

    // heretic-type scrollers
    zs_carry_east5 = 225,
    zs_carry_east10 = 226,
    zs_carry_east25 = 227,
    zs_carry_east30 = 228,
    zs_carry_east35 = 229,
    zs_carry_north5 = 230,
    zs_carry_north10 = 231,
    zs_carry_north25 = 232,
    zs_carry_north30 = 233,
    zs_carry_north35 = 234,
    zs_carry_south5 = 235,
    zs_carry_south10 = 236,
    zs_carry_south25 = 237,
    zs_carry_south30 = 238,
    zs_carry_south35 = 239,
    zs_carry_west5 = 240,
    zs_carry_west10 = 241,
    zs_carry_west25 = 242,
    zs_carry_west30 = 243,
    zs_carry_west35 = 244
};

#define ZDOOM_DAMAGE_MASK 0x0300
#define ZDOOM_SECRET_MASK 0x0400
#define ZDOOM_FRICTION_MASK 0x0800
#define ZDOOM_PUSH_MASK 0x1000

enum ZDoomLock {
    zk_none = 0,
    zk_red_card = 1,
    zk_blue_card = 2,
    zk_yellow_card = 3,
    zk_red_skull = 4,
    zk_blue_skull = 5,
    zk_yellow_skull = 6,
    zk_any = 100,
    zk_all = 101,
    zk_red = 129,
    zk_blue = 130,
    zk_yellow = 131,
    zk_redx = 132, // not sure why these redundant ones exist
    zk_bluex = 133,
    zk_yellowx = 134,
    zk_each_color = 229,
};

}