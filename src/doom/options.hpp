#pragma once

namespace doom {

class Game;

struct Options {
    static const Options& getDefault(Game* game);

    int weapon_recoil= 0;
    int monsters_remember= 0;
    int monster_infighting= 0;
    int monster_backing= 0;
    int monster_avoid_hazards= 0;
    int monkeys= 0;
    int monster_friction= 0;
    int help_friends= 0;
    int player_helpers= 0;
    int friend_distance= 0;
    int dog_jumping= 0;
    int comp_telefrag= 0;
    int comp_dropoff= 0;
    int comp_vile= 0;
    int comp_pain= 0;
    int comp_skull= 0;
    int comp_blazing= 0;
    int comp_doorlight= 0;
    int comp_model= 0;
    int comp_god= 0;
    int comp_falloff= 0;
    int comp_floors= 0;
    int comp_skymap= 0;
    int comp_pursuit= 0;
    int comp_doorstuck= 0;
    int comp_staylift= 0;
    int comp_zombie= 0;
    int comp_stairs= 0;
    int comp_infcheat= 0;
    int comp_zerotags= 0;
    int comp_moveblock= 0;
    int comp_respawn= 0;
    int comp_sound= 0;
    int comp_666= 0;
    int comp_soul= 0;
    int comp_maskedanim= 0;
    int comp_ouchface= 0;
    int comp_maxhealth= 0;
    int comp_translucency= 0;
    int comp_ledgeblock= 0;
    int comp_friendlyspawn= 0;
    int comp_voodooscroller= 0;
    int comp_reservedlineflag= 0;
};

}