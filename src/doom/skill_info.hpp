#pragma once

#include "doom/fixed.hpp"

#include <array>
#include <cstdint>

namespace doom {

constexpr uint16_t SI_SPAWN_MULTI =      0x0001;
constexpr uint16_t SI_FAST_MONSTERS =    0x0002;
constexpr uint16_t SI_INSTANT_REACTION = 0x0004;
constexpr uint16_t SI_DISABLE_CHEATS =   0x0008;
constexpr uint16_t SI_NO_PAIN =          0x0010;
constexpr uint16_t SI_DEFAULT_SKILL =    0x0020;
constexpr uint16_t SI_PLAYER_RESPAWN =   0x0080;
constexpr uint16_t SI_EASY_BOSS_BRAIN =  0x0100;
constexpr uint16_t SI_MUST_CONFIRM =     0x0200;
constexpr uint16_t SI_AUTO_USE_HEALTH =  0x0400;

typedef uint16_t SkillInfoFlags;

struct SkillInfo {
  Fixed ammo_factor;
  Fixed damage_factor;
  Fixed armor_factor;
  Fixed health_factor;
  Fixed monster_health_factor;
  Fixed friend_health_factor;
  int respawn_time;
  int spawn_filter;
  char key;
  const char* must_confirm;
  const char* name;
  const char* pic_name;
  int text_color;
  SkillInfoFlags flags;
};

extern const std::array<SkillInfo, 5> g_doomSkillInfos;

}