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
  State *state = nullptr;       /* a NULL state means not active */
  int     tics = 0;
  Fixed sx = 0;
  Fixed sy = 0;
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

struct Aim {
    Angle m_angle = 0;
    Fixed m_slope = 0;
    Fixed m_zOffset = 0;  
};

class Player : public Mobj {
public:
    Player(Game* game) : Mobj(game) {}
    Player(Player* reborn) : Mobj(*reborn) {}

    void playerThink(); // separate function because it needs to run before any thinker
    void deathThink();
    void kill(Mobj* source) override;
    void dealDamagePlayer(Mobj* inflictor, Mobj* source, int& damage);
    void applySectorDamage(int damage, int leak);
    void applySectorDamageEndLevel();
    void setupPsprites();
    void bringUpWeapon();
    void dropWeapon();
    void setPsprite(int position, Statenum stnum);
    void setPspritePtr(PspDef& psp, Statenum stnum);
    void movePsprites();
    void setInitialInventory();
    void bob(Angle angle, Fixed move);
    void forwardThrust(Angle angle, Fixed move);
    void thrust(Angle angle, Fixed move);
    void move();
    void calcHeight();
    void inSpecialSector();
    void onSpecialFlat(int floorType);
    void fireWeapon();
    void subtractAmmo(int vanillaAmount);
    void doAim(Angle angle, Aim& aim, uint64_t targetMask);
    void doAimBad(Angle angle, Aim& aim, uint64_t targetMask);
    void bulletSlope();
    void fireSomething(int adder);
    void gunShot(bool accurate);
    void handleExCmdLook();
    void giveCard(CardType card);
    void autoSwitchWeapon(WeaponType weapon);
    void touchSpecialThing(Mobj* special);
    void resetAfterTeleport();
    void collectSecret();

    int armorIncrease(int value);
    int healthIncrease(int value);

    bool checkAmmo();
    bool giveArmor(int aclass);
    bool giveBody(int num);
    bool givePower(int power);
    bool giveAmmoAutoSwitch(AmmoType ammo, int oldammo);
    bool giveAmmo(AmmoType type, int ammo);
    bool giveWeapon(WeaponType weapon, bool dropped);

    std::shared_ptr<Mobj> spawnPlayerMissile(MobjType type);

    Angle getPitch() const;

#define PSP_FN(name) static void name(Player& player, PspDef& psp)

    PSP_FN(weaponReady);
    PSP_FN(raise);
    PSP_FN(lower);
    PSP_FN(doRefire);
    PSP_FN(firePistol);
    PSP_FN(fireShotgun);
    PSP_FN(fireShotgun2);
    PSP_FN(fireCGun);
    PSP_FN(light0) { player.extralight = 0; }
    PSP_FN(light1) { player.extralight = 1; }
    PSP_FN(light2) { player.extralight = 2; }
    PSP_FN(checkReload);
    PSP_FN(gunFlash);
    PSP_FN(fireMissile);
    PSP_FN(fireBFG);
    PSP_FN(saw);
    PSP_FN(firePlasma);
    PSP_FN(bfgSpray);
    PSP_FN(punch);
    PSP_FN(openShotgun2);
    PSP_FN(loadShotgun2);
    PSP_FN(closeShotgun2);
    PSP_FN(bfgSound);
    PSP_FN(fireOldBFG);

#undef PSP_FN

public:

    PlayerState       playerstate = PST_REBORN;
    TicCmd            cmd;

    // Determine POV,
    //  including viewpoint bobbing during movement.
    // Focal origin above r.z
    Fixed             viewz = 0;
    // Base height above floor for viewz.
    Fixed             viewheight = 0;
    // Bob/squat speed.
    Fixed             deltaviewheight = 0;
    // bounded/scaled total momentum.
    Fixed             m_bob = 0;

    // This is only used between levels,
    // mo->health is used during levels.
    int                 playerHealth = 0;
    int                 armorpoints[NUMARMOR] = {0};
    // Armor type is 0-2.
    int                 armortype = 0;

    // Power ups. invinc and invis are tic counters.
    int                 powers[NUMPOWERS] = {0};
    bool           cards[NUMCARDS] = {0};
    bool           backpack = 0;

    // Frags, kills of other players.
    std::array<int, MAX_MAXPLAYERS>                 frags = {0};
    WeaponType        readyweapon;

    // Is wp_nochange if not changing.
    WeaponType        pendingweapon;

    bool           weaponowned[NUMWEAPONS] = {0};
    int                 ammo[NUMAMMO] = {0};
    int                 maxammo[NUMAMMO] = {0};

    // True if button down last tic.
    int                 attackdown = 0;
    int                 usedown = 0;

    // See CF flags above.
    int                 cheats = 0;

    // Refired shots are less accurate.
    int                 refire = 0;

    // For intermission stats.
    int                 killcount = 0;
    int                 itemcount = 0;
    int                 secretcount = 0;

    // For screen flashing (red or bright).
    int                 damagecount = 0;
    int                 bonuscount = 0;

    // Who did damage (NULL for floors/ceilings).
    std::shared_ptr<Mobj>             attacker = nullptr;

    // So gun flashes light up areas.
    int                 extralight = 0;

    // Current PLAYPAL, ???
    //  can be set to REDCOLORMAP for pain, etc.
    int                 fixedcolormap = 0;

    // Player skin colorshift,
    //  0-3 for which color to draw player.
    int                 colormap = 0;

    // Overlay view sprites (gun, etc).
    std::array<PspDef, NUMPSPRITES> psprites;

    // True if secret level has been done.
    bool           didsecret = 0;

    // e6y
    // All non original (new) fields of player_t struct are moved to bottom
    // for compatibility with overflow (from a deh) of player_t::ammo[NUMAMMO]

    /* killough 10/98: used for realistic bobbing (i.e. not simply overall speed)
    * mo->momx and mo->momy represent true momenta experienced by player.
    * This only represents the thrust that the player applies himself.
    * This avoids anomolies with such things as Boom ice and conveyors.
    */
    Fixed            playerMomx = 0, playerMomy = 0;      // killough 10/98

    //e6y
    int                 maxkilldiscount = 0;

    Fixed prev_viewz = 0;
    Angle prev_viewangle = 0;
    Angle prev_viewpitch = 0;

    // heretic
    int flyheight = 0;
    int lookdir = 0;
    bool centering = 0;
    std::array<Inventory, NUMINVENTORYSLOTS> inventory;
    ArtifactType readyArtifact;
    int artifactCount = 0;
    int inventorySlotNum = 0;
    int flamecount = 0;             // for flame thrower duration
    int chickenTics = 0;            // player is a chicken if > 0
    int chickenPeck = 0;            // chicken peck countdown
    std::shared_ptr<Mobj> rain1 = nullptr;              // active rain maker 1
    std::shared_ptr<Mobj> rain2 = nullptr;              // active rain maker 2

    // hexen
    PlayerClassType pclass = PCLASS_NULL;            // player class type
    int morphTics = 0;              // player is a pig if > 0
    int pieces = 0;                 // Fourth Weapon pieces
    int ravenkeys = 0;              // Track statusbar keys
    short yellowMessage = 0;
    int poisoncount = 0;            // screen flash for poison damage
    std::shared_ptr<Mobj> poisoner = nullptr;           // NULL for non-player mobjs
    unsigned int jumpTics = 0;      // delay the next jump for a moment
    unsigned int worldTimer = 0;    // total time the player's been playing

    // zdoom
    int hazardcount = 0;
    byte hazardinterval = 0;

    bool m_onGround = false;

    static Fixed s_bulletSlope;
};

struct PlayerInfo {
    PlayerClassType m_class = PCLASS_NULL;
    bool m_inGame = false;
    Player* m_player = nullptr;
    Mobj* m_mo = nullptr;
};

}