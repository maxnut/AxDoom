#pragma once

#include "doom/defs.hpp"
#include "doom/info.hpp"
#include "doom/mobj.hpp"
#include "doom/ticcmd.hpp"
#include <memory>

namespace doom {

constexpr int FF_FULLBRIGHT = 0x8000;  /* flag in thing->frame */
constexpr int FF_FRAMEMASK = 0x7fff;

enum PsprNum
{
  ps_weapon,
  ps_flash,
  NUMPSPRITES
};

struct PspDef
{
  State *state;       /* a NULL state means not active */
  int     tics;
  Fixed sx;
  Fixed sy;
};

enum
{
    CENTERWEAPON_OFF,
    CENTERWEAPON_HOR,
    CENTERWEAPON_HORVER,
    CENTERWEAPON_BOB,
    NUM_CENTERWEAPON,
};
    
//
// Player states.
//
enum PlayerState {
  // Playing or camping.
  PST_LIVE,
  // Dead on the ground, view follows killer.
  PST_DEAD,
  // Ready to restart/respawn???
  PST_REBORN

};

constexpr int CF_NOCLIP        = 0x01; // no clipping
constexpr int CF_GODMODE       = 0x02; // immune to damage
constexpr int CF_INFINITE_AMMO = 0x04; // infinite ammo
constexpr int CF_NOTARGET      = 0x08; // monsters don't target
constexpr int CF_FLY           = 0x10; // flying player

// heretic
struct Inventory {
    int type;
    int count;
};

// heretic
enum ArtifactType {
    arti_none,
    arti_invulnerability,
    arti_invisibility,
    arti_health,
    arti_superhealth,
    arti_tomeofpower,
    arti_torch,
    arti_firebomb,
    arti_egg,
    arti_fly,
    arti_teleport,
    NUMARTIFACTS,

    // hexen
    hexen_arti_none = arti_none,
    hexen_arti_invulnerability,
    hexen_arti_health,
    hexen_arti_superhealth,
    hexen_arti_healingradius,
    hexen_arti_summon,
    hexen_arti_torch,
    hexen_arti_egg,
    hexen_arti_fly,
    hexen_arti_blastradius,
    hexen_arti_poisonbag,
    hexen_arti_teleportother,
    hexen_arti_speed,
    hexen_arti_boostmana,
    hexen_arti_boostarmor,
    hexen_arti_teleport,
    // Puzzle artifacts
    hexen_arti_firstpuzzitem,
    hexen_arti_puzzskull = hexen_arti_firstpuzzitem,
    hexen_arti_puzzgembig,
    hexen_arti_puzzgemred,
    hexen_arti_puzzgemgreen1,
    hexen_arti_puzzgemgreen2,
    hexen_arti_puzzgemblue1,
    hexen_arti_puzzgemblue2,
    hexen_arti_puzzbook1,
    hexen_arti_puzzbook2,
    hexen_arti_puzzskull2,
    hexen_arti_puzzfweapon,
    hexen_arti_puzzcweapon,
    hexen_arti_puzzmweapon,
    hexen_arti_puzzgear1,
    hexen_arti_puzzgear2,
    hexen_arti_puzzgear3,
    hexen_arti_puzzgear4,
    HEXEN_NUMARTIFACTS
};

constexpr int NUMINVENTORYSLOTS = HEXEN_NUMARTIFACTS;

class Player : public Mobj {
public:
    Player(Game* game) : Mobj(game) {}
    Player(Player* reborn) : Mobj(*reborn) {}

    void kill(Mobj* source) override;
    void dealDamagePlayer(Mobj* inflictor, Mobj* source, int& damage);

    void setupPsprites();
    void bringUpWeapon();
    void dropWeapon();
    void setPsprite(int position, Statenum stnum);
    void setPspritePtr(PspDef& psp, Statenum stnum);
    void setInitialInventory();

public:

    PlayerState       playerstate = PST_REBORN;
    TicCmd            cmd;

    // Determine POV,
    //  including viewpoint bobbing during movement.
    // Focal origin above r.z
    Fixed             viewz;
    // Base height above floor for viewz.
    Fixed             viewheight;
    // Bob/squat speed.
    Fixed             deltaviewheight;
    // bounded/scaled total momentum.
    Fixed             bob;

    // This is only used between levels,
    // mo->health is used during levels.
    int                 health;
    int                 armorpoints[NUMARMOR];
    // Armor type is 0-2.
    int                 armortype;

    // Power ups. invinc and invis are tic counters.
    int                 powers[NUMPOWERS];
    bool           cards[NUMCARDS];
    bool           backpack;

    // Frags, kills of other players.
    std::array<int, MAX_MAXPLAYERS>                 frags;
    WeaponType        readyweapon;

    // Is wp_nochange if not changing.
    WeaponType        pendingweapon;

    bool           weaponowned[NUMWEAPONS];
    int                 ammo[NUMAMMO];
    int                 maxammo[NUMAMMO];

    // True if button down last tic.
    int                 attackdown;
    int                 usedown;

    // See CF flags above.
    int                 cheats;

    // Refired shots are less accurate.
    int                 refire = 0;

    // For intermission stats.
    int                 killcount;
    int                 itemcount;
    int                 secretcount;

    // For screen flashing (red or bright).
    int                 damagecount = 0;
    int                 bonuscount = 0;

    // Who did damage (NULL for floors/ceilings).
    std::shared_ptr<Mobj>             attacker;

    // So gun flashes light up areas.
    int                 extralight = 0;

    // Current PLAYPAL, ???
    //  can be set to REDCOLORMAP for pain, etc.
    int                 fixedcolormap = 0;

    // Player skin colorshift,
    //  0-3 for which color to draw player.
    int                 colormap;

    // Overlay view sprites (gun, etc).
    std::array<PspDef, NUMPSPRITES> psprites;

    // True if secret level has been done.
    bool           didsecret;

    // e6y
    // All non original (new) fields of player_t struct are moved to bottom
    // for compatibility with overflow (from a deh) of player_t::ammo[NUMAMMO]

    /* killough 10/98: used for realistic bobbing (i.e. not simply overall speed)
    * mo->momx and mo->momy represent true momenta experienced by player.
    * This only represents the thrust that the player applies himself.
    * This avoids anomolies with such things as Boom ice and conveyors.
    */
    Fixed            momx = 0, momy = 0;      // killough 10/98

    //e6y
    int                 maxkilldiscount;

    Fixed prev_viewz;
    Angle prev_viewangle;
    Angle prev_viewpitch;

    // heretic
    int flyheight;
    int lookdir;
    bool centering;
    std::array<Inventory, NUMINVENTORYSLOTS> inventory;
    ArtifactType readyArtifact;
    int artifactCount;
    int inventorySlotNum;
    int flamecount;             // for flame thrower duration
    int chickenTics = 0;            // player is a chicken if > 0
    int chickenPeck;            // chicken peck countdown
    std::shared_ptr<Mobj> rain1 = nullptr;              // active rain maker 1
    std::shared_ptr<Mobj> rain2 = nullptr;              // active rain maker 2

    // hexen
    PlayerClassType pclass = PCLASS_NULL;            // player class type
    int morphTics = 0;              // player is a pig if > 0
    int pieces;                 // Fourth Weapon pieces
    int ravenkeys;              // Track statusbar keys
    short yellowMessage;
    int poisoncount = 0;            // screen flash for poison damage
    std::shared_ptr<Mobj> poisoner;           // NULL for non-player mobjs
    unsigned int jumpTics;      // delay the next jump for a moment
    unsigned int worldTimer = 0;    // total time the player's been playing

    // zdoom
    int hazardcount;
    byte hazardinterval;

    bool m_onGround = false;
};

struct PlayerInfo {
    PlayerClassType m_class = PCLASS_NULL;
    bool m_inGame = false;
    Player* m_player = nullptr;
    Mobj* m_mo = nullptr;
};

}