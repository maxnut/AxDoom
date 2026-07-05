#pragma once

enum TrueThinkerclass {
    tc_mobj,
    tc_ceiling,
    tc_door,
    tc_floor,
    tc_plat,
    tc_flash,
    tc_strobe,
    tc_glow,
    tc_zdoom_glow,
    tc_elevator,
    tc_scroll_side,
    tc_scroll_side_control,
    tc_scroll_floor,
    tc_scroll_floor_control,
    tc_scroll_ceiling,
    tc_scroll_ceiling_control,
    tc_scroll_floor_carry,
    tc_scroll_floor_carry_control,
    tc_zdoom_scroll_floor,
    tc_zdoom_scroll_ceiling,
    tc_thrust,
    tc_pusher,
    tc_flicker,
    tc_zdoom_flicker,
    tc_friction,
    tc_light,
    tc_phase,
    tc_acs,
    tc_pillar,
    tc_floor_waggle,
    tc_ceiling_waggle,
    tc_poly_rotate,
    tc_poly_move,
    tc_poly_door,
    tc_quake,
    tc_ambient_source,
    tc_button,
    tc_player,
    tc_end
};

#define PLAYER_OFFSET(x) (offsetof(Player, x) - offsetof(Player, BEGIN_PLAYER_FIELDS))
#define MOBJ_OFFSET(x) (offsetof(Mobj, x) - offsetof(Mobj, BEGIN_MOBJ_FIELDS))

#define T_BEGIN_NAME(T) BEGIN_ ## T ## _FIELDS
#define T_END_NAME(T) END_ ## T ## _FIELDS

#define T_BEGIN(T) char T_BEGIN_NAME(T)
#define T_END(T) char T_END_NAME(T)

#define T_SIZE(T) (offsetof(T, T_END_NAME(T)) - offsetof(T, T_BEGIN_NAME(T)))

#define T_PTR(T, t) ((char*)(t) + offsetof(T, T_BEGIN_NAME(T)))