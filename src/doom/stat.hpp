#pragma once

constexpr int BACKUPTICS = 12;

enum MbfComp {
    comp_telefrag,
    comp_dropoff,
    comp_vile,
    comp_pain,
    comp_skull,
    comp_blazing,
    comp_doorlight,
    comp_model,
    comp_god,
    comp_falloff,
    comp_floors,
    comp_skymap,
    comp_pursuit,
    comp_doorstuck,
    comp_staylift,
    comp_zombie,
    comp_stairs,
    comp_infcheat,
    comp_zerotags,
    comp_moveblock,
    comp_respawn, /* cph - alias of comp_respawnfix from eternity */
    comp_sound,
    comp_666,
    comp_soul,
    comp_maskedanim,

    //e6y
    comp_ouchface,
    comp_maxhealth,
    comp_translucency,

    // mbf21
    comp_ledgeblock,
    comp_friendlyspawn,
    comp_voodooscroller,
    comp_reservedlineflag,

    MBF_COMP_TOTAL = 32 // limit in MBF format
};

enum CompErr {
    comperr_passuse,
    comperr_hangsolid,
    comperr_blockmap,

    COMPERR_NUM
};

constexpr int LF_SET_ANGLE = 0x01;
constexpr int LEAVE_VICTORY = -1;