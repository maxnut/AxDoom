#pragma once

#include "doom/defs.hpp"
#include "doom/mobj.hpp"
#include <memory>

namespace doom {

struct Player : public Mobj {
    playerstate_t       playerstate;
    ticcmd_t            cmd;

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
    int                 frags[MAX_MAXPLAYERS];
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
    int                 refire;

    // For intermission stats.
    int                 killcount;
    int                 itemcount;
    int                 secretcount;

    // For screen flashing (red or bright).
    int                 damagecount;
    int                 bonuscount;

    // Who did damage (NULL for floors/ceilings).
    std::shared_ptr<Mobj>             attacker;

    // So gun flashes light up areas.
    int                 extralight;

    // Current PLAYPAL, ???
    //  can be set to REDCOLORMAP for pain, etc.
    int                 fixedcolormap;

    // Player skin colorshift,
    //  0-3 for which color to draw player.
    int                 colormap;

    // Overlay view sprites (gun, etc).
    pspdef_t            psprites[NUMPSPRITES];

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
    Fixed            momx, momy;      // killough 10/98

    //e6y
    int                 maxkilldiscount;

    Fixed prev_viewz;
    Angle prev_viewangle;
    Angle prev_viewpitch;

    // heretic
    int flyheight;
    int lookdir;
    bool centering;
    inventory_t inventory[NUMINVENTORYSLOTS];
    artitype_t readyArtifact;
    int artifactCount;
    int inventorySlotNum;
    int flamecount;             // for flame thrower duration
    int chickenTics;            // player is a chicken if > 0
    int chickenPeck;            // chicken peck countdown
    std::shared_ptr<Mobj> rain1;              // active rain maker 1
    std::shared_ptr<Mobj> rain2;              // active rain maker 2

    // hexen
    PlayerClass pclass;            // player class type
    int morphTics;              // player is a pig if > 0
    int pieces;                 // Fourth Weapon pieces
    int ravenkeys;              // Track statusbar keys
    short yellowMessage;
    int poisoncount;            // screen flash for poison damage
    std::shared_ptr<Mobj> poisoner;           // NULL for non-player mobjs
    unsigned int jumpTics;      // delay the next jump for a moment
    unsigned int worldTimer;    // total time the player's been playing

    // zdoom
    int hazardcount;
    byte hazardinterval;
};

struct PlayerInfo {
    PlayerClass m_class = PCLASS_NULL;
    bool m_inGame = false;
};

}