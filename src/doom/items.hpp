#pragma once

#include "doom/defs.hpp"

#include <array>

namespace doom {

constexpr int WIF_ENABLEAPS = 0x00000001; // [XA] enable "ammo per shot" field for native Doom weapon codepointers
constexpr int WPF_NOFLAG =         0x00000000; // no flag
constexpr int WPF_NOTHRUST =       0x00000001; // doesn't thrust Mobj's
constexpr int WPF_SILENT =         0x00000002; // weapon is silent
constexpr int WPF_NOAUTOFIRE =     0x00000004; // weapon won't autofire in A_WeaponReady
constexpr int WPF_FLEEMELEE =      0x00000008; // monsters consider it a melee weapon
constexpr int WPF_AUTOSWITCHFROM = 0x00000010; // can be switched away from when ammo is picked up
constexpr int WPF_NOAUTOSWITCHTO =   0x00000020; // cannot be switched to when ammo is picked up

struct WeaponInfo {
  AmmoType    ammo;
  int         upstate;
  int         downstate;
  int         readystate;
  int         atkstate;
  int         holdatkstate;
  int         flashstate;
  int         ammopershot;
  int         intflags;
  int         flags;
};

extern std::array<WeaponInfo, NUMWEAPONS+2> g_doomWeaponInfo;

}