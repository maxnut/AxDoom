#include "skill_info.hpp"

namespace doom {

extern const std::array<SkillInfo, 5> g_doomSkillInfos = {
    SkillInfo{
        .ammo_factor = FRACUNIT * 2,
        .damage_factor = FRACUNIT / 2,
        .spawn_filter = 1,
        .key = 'i',
        .name = "I'm too young to die.",
        .pic_name = "M_JKILL",
        .flags = SI_EASY_BOSS_BRAIN
    },
    SkillInfo{
        .spawn_filter = 2,
        .key = 'h',
        .name = "Hey, not too rough.",
        .pic_name = "M_ROUGH",
        .flags = SI_EASY_BOSS_BRAIN
    },
    SkillInfo{
        .spawn_filter = 3,
        .key = 'h',
        .name = "Hurt me plenty.",
        .pic_name = "M_HURT",
        .flags = 0
    },
    SkillInfo{
        .spawn_filter = 4,
        .key = 'u',
        .name = "Ultra-Violence.",
        .pic_name = "M_ULTRA",
        .flags = 0
    },
    SkillInfo{
        .ammo_factor = FRACUNIT * 2,
        .respawn_time = 12,
        .spawn_filter = 5,
        .key = 'n',
        .name = "Nightmare!",
        .pic_name = "M_NMARE",
        .flags = SI_FAST_MONSTERS | SI_INSTANT_REACTION | SI_MUST_CONFIRM
    },
};

}