#pragma once

// Game mode handling - identify IWAD version
//  to handle IWAD dependend animations etc.
#include "doom/fixed.hpp"
#include <array>
#include <vector>

namespace doom {

enum GameMode {
	shareware,    // DOOM 1 shareware, E1, M9
	registered,   // DOOM 1 registered, E3, M27
	commercial,   // DOOM 2 retail, E1 M34  (DOOM 2 german edition not handled)
	retail,       // DOOM 1 retail, E4, M36
	indetermined  // Well, no IWAD found.
};

// Mission packs - might be useful for TC stuff?
enum class Mission {
	doom,         // DOOM 1
	doom2,        // DOOM 2
	pack_tnt,     // TNT mission pack
	pack_plut,    // Plutonia pack
	pack_nerve,   // No Rest For The Living
	tc_hacx,      // HACX - Twitch 'n Kill
	tc_chex,      // Chex Quest
	tc_chex3v,    // Chex Quest 3: Vanilla/Modding Edition
	tc_rekkr,     // REKKR
	tc_freedoom,  // Freedoom
	none
};

// Identify language to use, software localization.
enum Language {
	english,
	french,
	german,
	unknown
};

// It is educational but futile to change this
//  scaling e.g. to 2. Drawing of status bar,
//  menues etc. is tied to the scale implied
//  by the graphics.

constexpr double INV_ASPECT_RATIO = 0.625; /* 0.75, ideally */

// The maximum number of players, multiplayer/networking.
constexpr int MAX_MAXPLAYERS = 8;

// killough 2/28/98: A ridiculously large number
// of players, the most you'll ever need in a demo
// or savegame. This is used to prevent problems, in
// case more players in a game are supported later.
constexpr int FUTURE_MAXPLAYERS = 32;

// phares 5/14/98:
// DOOM Editor Numbers (aka doomednum in mobj_t)

constexpr int DEN_PLAYER5 = 4001;
constexpr int DEN_PLAYER6 = 4002;
constexpr int DEN_PLAYER7 = 4003;
constexpr int DEN_PLAYER8 = 4004;

// State updates, number of tics / second.
constexpr int TICRATE = 35;

// The current state of the game: whether we are playing, gazing
// at the intermission screen, the game final animation, or a demo.

enum GameState {
	GS_DEFAULT = -1,
	GS_LEVEL,
	GS_INTERMISSION,
	GS_FINALE,
	GS_DEMOSCREEN
};

//
// Difficulty/skill settings/filters.
//
// These are Thing flags

// Skill flags.
constexpr int MTF_EASY = 0x0001;
constexpr int MTF_NORMAL =       0x0002;
constexpr int MTF_HARD =         0x0004;
// Deaf monsters/do not react to sound.
constexpr int MTF_AMBUSH =       0x0008;

/* killough 11/98 */
constexpr int MTF_NOTSINGLE =    0x0010;
constexpr int MTF_NOTDM =        0x0020;
constexpr int MTF_NOTCOOP =      0x0040;
constexpr int MTF_FRIEND =       0x0080;
constexpr int MTF_RESERVED =     0x0100;

// hexen
constexpr int MTF_DORMANT =      0x0010;
constexpr int MTF_FIGHTER =      0x0020;
constexpr int MTF_CLERIC =       0x0040;
constexpr int MTF_MAGE =         0x0080;
constexpr int MTF_GSINGLE =      0x0100;
constexpr int MTF_GCOOP =        0x0200;
constexpr int MTF_GDEATHMATCH =  0x0400;

// zdoom
constexpr int MTF_TRANSLUCENT =  0x0800;
constexpr int MTF_INVISIBLE =    0x1000;
constexpr int MTF_FRIENDLY =     0x2000;
constexpr int MTF_STANDSTILL =   0x4000;
constexpr int MTF_COUNTSECRET =  0x8000;
constexpr int MTF_SKILL1 =   0x00010000;
constexpr int MTF_SKILL2 =   0x00020000;
constexpr int MTF_SKILL3 =   0x00040000;
constexpr int MTF_SKILL4 =   0x00080000;
constexpr int MTF_SKILL5 =   0x00100000;

//
// Key cards.
//

enum CardType {
	it_bluecard,
	it_yellowcard,
	it_redcard,
	it_blueskull,
	it_yellowskull,
	it_redskull,
	DOOM_NUMCARDS,

	// heretic
	key_blue = 0,
	key_yellow,
	key_green,

	// hexen
	key_1 = 0,
	key_2,
	key_3,
	key_4,
	key_5,
	key_6,
	key_7,
	key_8,
	key_9,
	key_a,
	key_b,
	NUMCARDS
};

// indicating user has not changed weapon.
enum WeaponType {
	wp_fist,
	wp_pistol,
	wp_shotgun,
	wp_chaingun,
	wp_missile,
	wp_plasma,
	wp_bfg,
	wp_chainsaw,
	wp_supershotgun,

	// heretic
	wp_staff = 0,
	wp_goldwand,
	wp_crossbow,
	wp_blaster,
	wp_skullrod,
	wp_phoenixrod,
	wp_mace,
	wp_gauntlets,
	wp_beak,

	NUMWEAPONS,
	wp_nochange,             // No pending weapon change.

	// hexen
	wp_first = 0,
	wp_second,
	wp_third,
	wp_fourth,
	HEXEN_NUMWEAPONS
};

enum AmmoType {
	am_clip,    // Pistol / chaingun ammo.
	am_shell,   // Shotgun / double barreled shotgun.
	am_cell,    // Plasma rifle, BFG.
	am_misl,    // Missile launcher.
	DOOM_NUMAMMO,

	// heretic
	am_goldwand = 0,
	am_crossbow,
	am_blaster,
	am_skullrod,
	am_phoenixrod,
	am_mace,
	HERETIC_NUMAMMO,

	NUMAMMO = HERETIC_NUMAMMO,
	am_noammo,   // fist, chainsaw, staff, gauntlets

	// hexen
	MANA_1 = 0,
	MANA_2,
	NUMMANA,
	MANA_BOTH,
	MANA_NONE = am_noammo
};

// Power up artifacts.
enum PowerupType {
	pw_invulnerability,
	pw_strength,
	pw_invisibility,
	pw_ironfeet,
	pw_allmap,
	pw_infrared,

	// heretic
	pw_weaponlevel2,
	pw_flight,
	pw_shield,
	pw_health2,

	// hexen
	pw_speed,
	pw_minotaur,

	NUMPOWERS
};

// Power up durations (how many seconds till expiration).
enum PowerupDuration {
	INVULNTICS   = (30*TICRATE),
	INVISTICS    = (60*TICRATE),
	INFRATICS    = (120*TICRATE),
	IRONTICS     = (60*TICRATE),
	WPNLEV2TICS  = (40*TICRATE),
	FLIGHTTICS   = (60*TICRATE),
	SPEEDTICS    = (45*TICRATE),
	MORPHTICS    = (40*TICRATE),
	MAULATORTICS = (25*TICRATE)
};

// DOOM keyboard definition.
// This is the stuff configured by Setup.Exe.
// Most key data are simple ascii (uppercased).

constexpr int KEYD_RIGHTARROW =  0xae;
constexpr int KEYD_LEFTARROW =   0xac;
constexpr int KEYD_UPARROW =     0xad;
constexpr int KEYD_DOWNARROW =   0xaf;
constexpr int KEYD_ESCAPE =      27;
constexpr int KEYD_ENTER =       13;
constexpr int KEYD_TAB =         9;
constexpr int KEYD_F1 =          (0x80+0x3b);
constexpr int KEYD_F2 =          (0x80+0x3c);
constexpr int KEYD_F3 =          (0x80+0x3d);
constexpr int KEYD_F4 =          (0x80+0x3e);
constexpr int KEYD_F5 =          (0x80+0x3f);
constexpr int KEYD_F6 =          (0x80+0x40);
constexpr int KEYD_F7 =          (0x80+0x41);
constexpr int KEYD_F8 =          (0x80+0x42);
constexpr int KEYD_F9 =          (0x80+0x43);
constexpr int KEYD_F10 =         (0x80+0x44);
constexpr int KEYD_F11 =         (0x80+0x57);
constexpr int KEYD_F12 =         (0x80+0x58);
constexpr int KEYD_BACKSPACE =   127;
constexpr int KEYD_PAUSE =       0xff;
constexpr int KEYD_EQUALS =      0x3d;
constexpr int KEYD_MINUS =       0x2d;
constexpr int KEYD_RSHIFT =      (0x80+0x36);
constexpr int KEYD_RCTRL =       (0x80+0x1d);
constexpr int KEYD_RALT =        (0x80+0x38);
constexpr int KEYD_LALT =        KEYD_RALT;
constexpr int KEYD_CAPSLOCK =    0xba;                                        // phares
constexpr int KEYD_PRINTSC =     0xfe;

// phares 3/2/98:
constexpr int KEYD_INSERT =      0xd2;
constexpr int KEYD_HOME =        0xc7;
constexpr int KEYD_PAGEUP =      0xc9;
constexpr int KEYD_PAGEDOWN =    0xd1;
constexpr int KEYD_DEL =         0xc8;
constexpr int KEYD_END =         0xcf;
constexpr int KEYD_SCROLLLOCK =  0xc6;
constexpr int KEYD_SPACEBAR =    0x20;
// phares 3/2/98

constexpr int KEYD_NUMLOCK =     0xC5;                 // killough 3/6/98

// cph - Add the numeric keypad keys, as suggested by krose 4/22/99:
// The way numbers are assigned to keys is a mess, but it's too late to
// change that easily. At least these additions are don neatly.
// Codes 0x100-0x200 are reserved for number pad

constexpr int KEYD_KEYPAD0 =       (0x100 + '0');
constexpr int KEYD_KEYPAD1 =       (0x100 + '1');
constexpr int KEYD_KEYPAD2 =       (0x100 + '2');
constexpr int KEYD_KEYPAD3 =       (0x100 + '3');
constexpr int KEYD_KEYPAD4 =       (0x100 + '4');
constexpr int KEYD_KEYPAD5 =       (0x100 + '5');
constexpr int KEYD_KEYPAD6 =       (0x100 + '6');
constexpr int KEYD_KEYPAD7 =       (0x100 + '7');
constexpr int KEYD_KEYPAD8 =       (0x100 + '8');
constexpr int KEYD_KEYPAD9 =       (0x100 + '9');
constexpr int KEYD_KEYPADENTER =   (0x100 + KEYD_ENTER);
constexpr int KEYD_KEYPADDIVIDE =  (0x100 + '/');
constexpr int KEYD_KEYPADMULTIPLY =  (0x100 + '*');
constexpr int KEYD_KEYPADMINUS =   (0x100 + '-');
constexpr int KEYD_KEYPADPLUS =    (0x100 + '+');
constexpr int KEYD_KEYPADPERIOD =  (0x100 + '.');

// haleyjd: virtual keys
constexpr int KEYD_MOUSE1 =      (0x80 + 0x60);
constexpr int KEYD_MOUSE2 =      (0x80 + 0x61);
constexpr int KEYD_MOUSE3 =      (0x80 + 0x62);
constexpr int KEYD_MWHEELUP =    (0x80 + 0x6b);
constexpr int KEYD_MWHEELDOWN =  (0x80 + 0x6c);
constexpr int KEYD_MWHEELLEFT =  (0X80 + 0X6d);
constexpr int KEYD_MWHEELRIGHT =  (0X80 + 0X6e);

// phares 3/20/98:
//
// Player friction is variable, based on controlling
// linedefs. More friction can create mud, sludge,
// magnetized floors, etc. Less friction can create ice.

constexpr int MORE_FRICTION_MOMENTUM =  15000;       // mud factor based on momentum
constexpr int ORIG_FRICTION =           0xE800;      // original value
constexpr int ORIG_FRICTION_FACTOR =    2048;        // original value
constexpr int FRICTION_FLY =            0xeb00;

// heretic

constexpr int FRICTION_LOW =  0xf900;
constexpr int TELEFOGHEIGHT =  (32*FRACUNIT);
constexpr int ANG1_X =           0x01000000;

constexpr int FOOTCLIPSIZE =  10*FRACUNIT;

// Any floor type >= FLOOR_LIQUID will floorclip sprites (hexen)
enum FloorType {
	FLOOR_SOLID,
	FLOOR_ICE,
	FLOOR_LIQUID,
	FLOOR_WATER,
	FLOOR_LAVA,
	FLOOR_SLUDGE
};

constexpr int USE_GWND_AMMO_1 =  1;
constexpr int USE_GWND_AMMO_2 =  1;
constexpr int USE_CBOW_AMMO_1 =  1;
constexpr int USE_CBOW_AMMO_2 =  1;
constexpr int USE_BLSR_AMMO_1 =  1;
constexpr int USE_BLSR_AMMO_2 =  5;
constexpr int USE_SKRD_AMMO_1 =  1;
constexpr int USE_SKRD_AMMO_2 =  5;
constexpr int USE_PHRD_AMMO_1 =  1;
constexpr int USE_PHRD_AMMO_2 =  1;
constexpr int USE_MACE_AMMO_1 =  1;
constexpr int USE_MACE_AMMO_2 =  5;

constexpr int TOCENTER =  -8;

constexpr int BLINKTHRESHOLD =  (4*32);

// TODO_HEXEN: BLINKTHRESHOLD is (4*35)

//hexen

// The top 3 bits of the artifact field in the ticcmd_t struct are used
//              as additional flags
constexpr int AFLAG_MASK =     0x3F;
constexpr int AFLAG_SUICIDE =  0x40;
constexpr int AFLAG_JUMP =     0x80;

enum ArmorType {
    ARMOR_ARMOR,
    ARMOR_SHIELD,
    ARMOR_HELMET,
    ARMOR_AMULET,
    NUMARMOR
};

enum PlayerClassType {
  PCLASS_NULL,
  PCLASS_FIGHTER,
  PCLASS_CLERIC,
  PCLASS_MAGE,
  PCLASS_PIG,
  NUMCLASSES
};

struct PlayerClass {
	std::array<int, NUMARMOR> m_armorIncrement;
	int m_autoArmorSave;
	int m_armorMax;

	std::array<Fixed, 2> m_forwardMove;
	std::array<Fixed, 2> m_sideMove;
	Fixed m_strollerThreshold;
	Fixed m_turboThreshold;

	int m_normalState;
	int m_runState;
	int m_fireWeaponState;
	int m_attackState;
	int m_attackEndState;
};

using ManaType = AmmoType;

constexpr int MAX_MANA =  200;

constexpr int WPIECE1 =  1;
constexpr int WPIECE2 =  2;
constexpr int WPIECE3 =  4;

enum {
    SEQ_PLATFORM,
    SEQ_PLATFORM_HEAVY,         // same script as a normal platform
    SEQ_PLATFORM_METAL,
    SEQ_PLATFORM_CREAK,         // same script as a normal platform
    SEQ_PLATFORM_SILENCE,
    SEQ_PLATFORM_LAVA,
    SEQ_PLATFORM_WATER,
    SEQ_PLATFORM_ICE,
    SEQ_PLATFORM_EARTH,
    SEQ_PLATFORM_METAL2,
    SEQ_DOOR_STONE,
    SEQ_DOOR_HEAVY,
    SEQ_DOOR_METAL,
    SEQ_DOOR_CREAK,
    SEQ_DOOR_SILENCE,
    SEQ_DOOR_LAVA,
    SEQ_DOOR_WATER,
    SEQ_DOOR_ICE,
    SEQ_DOOR_EARTH,
    SEQ_DOOR_METAL2,
    SEQ_ESOUND_WIND,
    SEQ_NUMSEQ
};

enum SequenceType {
	SEQTYPE_STONE,
	SEQTYPE_HEAVY,
	SEQTYPE_METAL,
	SEQTYPE_CREAK,
	SEQTYPE_SILENCE,
	SEQTYPE_LAVA,
	SEQTYPE_WATER,
	SEQTYPE_ICE,
	SEQTYPE_EARTH,
	SEQTYPE_METAL2,
	SEQTYPE_NUMSEQ
};

constexpr int MAX_INTRMSN_MESSAGE_SIZE =  1024;

// Puzzle artifacts

constexpr const char* TXT_ARTIPUZZSKULL =      "YORICK'S SKULL";
constexpr const char* TXT_ARTIPUZZGEMBIG =     "HEART OF D'SPARIL";
constexpr const char* TXT_ARTIPUZZGEMRED =     "RUBY PLANET";
constexpr const char* TXT_ARTIPUZZGEMGREEN1 =  "EMERALD PLANET";
constexpr const char* TXT_ARTIPUZZGEMGREEN2 =  "EMERALD PLANET";
constexpr const char* TXT_ARTIPUZZGEMBLUE1 =   "SAPPHIRE PLANET";
constexpr const char* TXT_ARTIPUZZGEMBLUE2 =   "SAPPHIRE PLANET";
constexpr const char* TXT_ARTIPUZZBOOK1 =      "DAEMON CODEX";
constexpr const char* TXT_ARTIPUZZBOOK2 =      "LIBER OSCURA";
constexpr const char* TXT_ARTIPUZZSKULL2 =     "FLAME MASK";
constexpr const char* TXT_ARTIPUZZFWEAPON =    "GLAIVE SEAL";
constexpr const char* TXT_ARTIPUZZCWEAPON =    "HOLY RELIC";
constexpr const char* TXT_ARTIPUZZMWEAPON =    "SIGIL OF THE MAGUS";
constexpr const char* TXT_ARTIPUZZGEAR =       "CLOCK GEAR";
constexpr const char* TXT_USEPUZZLEFAILED =    "YOU CANNOT USE THIS HERE";

struct SpriteFrame {
	SpriteFrame() {
		m_idx.fill(-1);
	}
	int m_rotate = -1;
	std::array<short, 16> m_idx;
	unsigned short m_flip = -1;
};

struct SpriteDef {
	std::vector<SpriteFrame> m_spriteFrames;
};

}