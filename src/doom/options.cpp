#include "options.hpp"
#include "doom/game.hpp"
#include "type.hpp"

namespace doom {

static const Options default_vanilla_options = {.weapon_recoil = 0,
                                                .monsters_remember = 0,
                                                .monster_infighting = 1,
                                                .monster_backing = 0,
                                                .monster_avoid_hazards = 0,
                                                .monkeys = 0,
                                                .monster_friction = 0,
                                                .help_friends = 0,
                                                .player_helpers = 0,
                                                .friend_distance = 0,
                                                .dog_jumping = 0};

static const Options default_boom_options = {.weapon_recoil = 0,
                                             .monsters_remember = 1,
                                             .monster_infighting = 1,
                                             .monster_backing = 0,
                                             .monster_avoid_hazards = 0,
                                             .monkeys = 0,
                                             .monster_friction = 0,
                                             .help_friends = 0,
                                             .player_helpers = 0,
                                             .friend_distance = 0,
                                             .dog_jumping = 0};

static const Options default_mbf_options = {
    .weapon_recoil = 0,
    .monsters_remember = 1,
    .monster_infighting = 1,
    .monster_backing = 0,
    .monster_avoid_hazards = 1,
    .monkeys = 0,
    .monster_friction = 1,
    .help_friends = 0,
    .player_helpers = 0,
    .friend_distance = 128,
    .dog_jumping = 1,

    .comp_telefrag = 0,
    .comp_dropoff = 0,
    .comp_vile = 0,
    .comp_pain = 0,
    .comp_skull = 0,
    .comp_blazing = 0,
    .comp_doorlight = 0,
    .comp_model = 0,
    .comp_god = 0,
    .comp_falloff = 0,
    .comp_floors = 0,
    .comp_skymap = 0,
    .comp_pursuit = 0,
    .comp_doorstuck = 0,
    .comp_staylift = 0,
    .comp_zombie = 1,
    .comp_stairs = 0,
    .comp_infcheat = 0,
    .comp_zerotags = 0

    // These are not configurable:
    // .comp_moveblock = 0,
    // .comp_respawn = 1,
    // .comp_sound = 0,
    // .comp_666 = 0,
    // .comp_soul = 1,
    // .comp_maskedanim = 0,
    // .comp_ouchface = 1,
    // .comp_maxhealth = 0,
    // .comp_translucency = 0,
    // .comp_ledgeblock = 0,
    // .comp_friendlyspawn = 1,
    // .comp_voodooscroller = 1,
    // .comp_reservedlineflag = 1,
};

static const Options default_latest_options = {
    .weapon_recoil = 0,
    .monsters_remember = 1,
    .monster_infighting = 1,
    .monster_backing = 0,
    .monster_avoid_hazards = 1,
    .monkeys = 0,
    .monster_friction = 1,
    .help_friends = 0,
    .player_helpers = 0,
    .friend_distance = 128,
    .dog_jumping = 1,

    .comp_telefrag = 0,
    .comp_dropoff = 0,
    .comp_vile = 0,
    .comp_pain = 0,
    .comp_skull = 0,
    .comp_blazing = 0,
    .comp_doorlight = 0,
    .comp_model = 0,
    .comp_god = 0,
    .comp_falloff = 0,
    .comp_floors = 0,
    .comp_skymap = 0,
    .comp_pursuit = 1,
    .comp_doorstuck = 0,
    .comp_staylift = 0,
    .comp_zombie = 1,
    .comp_stairs = 0,
    .comp_infcheat = 0,
    .comp_zerotags = 0,

    .comp_moveblock = 0,
    .comp_respawn = 0,
    .comp_sound = 0,
    .comp_666 = 0,
    .comp_soul = 0,
    .comp_maskedanim = 0,
    .comp_ouchface = 0,
    .comp_maxhealth = 0,
    .comp_translucency = 0,
    .comp_ledgeblock = 1,
    .comp_friendlyspawn = 1,
    .comp_voodooscroller = 0,
    .comp_reservedlineflag = 1,
};

const Options& Options::getDefault(Game* game) {
    if (game->hasDemoCompatibility()) {
        return default_vanilla_options;
    }

    if (!game->hasMBFFeatures()) {
        return default_boom_options;
    }

    // for (i = 0; option_list[i].value; ++i) // TODO parse options
    //     if (parsed_option_list[i].found)
    //         *option_list[i].value = parsed_option_list[i].value;

    if(game->m_compLevel == mbf_compatibility) {
        return default_mbf_options;
    }

    return default_latest_options;
}

}