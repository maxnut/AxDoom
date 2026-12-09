#pragma once

#include "cast.hpp"
#include "doom/info.hpp"
#include "doom/map_types.hpp"
#include "doom/play/thinker.hpp"
#include "doom/save.hpp"
#include "shaders.hpp"
#include "sounds.hpp"
#include <variant>

namespace doom {

struct MobjHandle {
    MobjHandle() = default;
    MobjHandle(std::shared_ptr<Mobj> mobj) { m_data = mobj; }
    MobjHandle(std::nullptr_t null) { m_data = null; }

    bool operator==(Mobj* other) const { return std::get<0>(m_data).get() == other; }
    operator bool() const { return std::get<0>(m_data) != nullptr; }
    operator std::shared_ptr<Mobj>() { return std::get<0>(m_data); }
    std::shared_ptr<Mobj> operator->() { return std::get<0>(m_data); }
    Mobj* get() { return std::get<0>(m_data).get(); }
    operator std::shared_ptr<Mobj>() const { return std::get<0>(m_data); }
    std::shared_ptr<Mobj> operator->() const { return std::get<0>(m_data); }
    Mobj* get() const { return std::get<0>(m_data).get(); }

    std::variant<std::shared_ptr<Mobj>, int64_t> m_data;
};

enum {
  MIF_FALLING               = (1<<0), // Object is falling
  MIF_ARMED                 = (1<<1), // Object is armed (for MF_TOUCHY objects)
  MIF_SCROLLING             = (1<<2), // Object is affected by scroller / pusher / puller
  MIF_PLAYER_DAMAGED_BARREL = (1<<3),
  MIF_SPAWNED_BY_ICON       = (1<<4),
  MIF_SPAWNED_BY_DSPARIL    = (1<<5),
  MIF_DSPARIL_FIRST_PHASE   = (1<<6), // [AR] Skip the double kill of D'Sparil's phases
  MIF_FAKE                  = (1<<7), // Not a real thing, transient (e.g., for cheats)
  MIF_LINEDONE              = (1<<8), // Object has activated W1 or S1 linedef via DEH frame
  MIF_INTERP_CAPTURE        = (1<<9), // [AR] Capture interpolation once per tic
};

struct Specialval {
    int i = 0;
    MobjHandle m = nullptr;
};

class Mobj : public Thinker, public SoundOrigin {
public:
    Mobj(Game* game)
        : Thinker(game) {}

    virtual void kill(Mobj* source);

    void think() override;

    Fixed getGravity() const;
    Fixed avoidDropoff();

    Fixed getX() const override { return x; }
    Fixed getY() const override { return y; }
    Fixed getZ() const override { return z; }

    int getSpawnHealth() const;
    int getFloorType() const;
    int getFriction(int* frictionFactor);
    int hitFloor();
    int isUnderDamage() const;
    int faceMobj(Mobj* target, Angle* delta);

    bool isAlive() const;
    bool isSentient() const;
    bool isTeleportDestination() const;
    bool isMapSpot() const;
    bool useTeleportDestinationHeight() const;
    bool isInfightingImmune(Mobj* source) const;
    bool isProjectileImmune(Mobj* source) const;
    bool isSplashImmune(Mobj* spot) const;
    bool setState(Statenum state);
    bool isVisible(Mobj* mo, bool allAround);
    bool lookForPlayers(bool allAround);
    bool lookForMonsters(bool allAround);
    bool lookForTargets(bool allAround);
    bool isOnLift() const;
    bool move(bool dropoff);
    bool smartMove();
    bool tryWalk();
    bool checkRange(Fixed range);
    bool checkMeleeRange();
    bool hitFriend();
    bool checkMissileRange();
    bool helpFriend();
    bool checkMissileSpawn();
    bool healCorpse(int radius, Statenum healstate, SfxEnum healsound);
    bool checkBossDeath();
    bool seekerMissile(Mobj** seekTarget, Angle thresh, Angle turnMax, bool seekcenter);
    bool isInvisible() const;

    void linkFromPosition();
    void unlinkFromPosition();
    void dealDamage(Mobj* inflictor, Mobj* source, int damage);
    void XYMovement();
    void ZMovement();
    void floorBounceMissile();
    void doNewChaseDir(Fixed deltax, Fixed deltay);
    void newChaseDir();
    void explodeMissile();
    void painShootSkull(Angle angle);
    void startSound(int sfxId);
    void nightmareRespawn();

    std::shared_ptr<Mobj> spawnMissile(Mobj* dest, MobjType type);

    static std::shared_ptr<Mobj> ref(Mobj* mobj) { return mobj ? cast<Mobj>(mobj->shared_from_this()) : nullptr; }

    static std::shared_ptr<Mobj> substNullMobj(std::shared_ptr<Mobj> mobj, Game* game);
    static void noiseAlert(Mobj* target, Mobj* emitter);
    static void scream(Mobj& actor);
    static void xScream(Mobj& actor);
    static void pain(Mobj& actor);
    static void fall(Mobj& actor);
    static void faceTarget(Mobj& actor);
    static void look(Mobj& actor);
    static void chase(Mobj& actor);
    static void explode(Mobj& actor);
    static void posAttack(Mobj& actor);
    static void sPosAttack(Mobj& actor);
    static void cPosAttack(Mobj& actor);
    static void cPosRefire(Mobj& actor);
    static void spidRefire(Mobj& actor);
    static void bspiAttack(Mobj& actor);
    static void troopAttack(Mobj& actor);
    static void sargAttack(Mobj& actor);
    static void bfgSpray(Mobj& actor);
    static void vileChase(Mobj& actor);
    static void fire(Mobj& actor);
    static void vileTarget(Mobj& actor);
    static void startFire(Mobj& actor);
    static void fireCrackle(Mobj& actor);
    static void doTracer(Mobj& actor);
    static void headAttack(Mobj& actor);
    static void cyberAttack(Mobj& actor);
    static void bruisAttack(Mobj& actor);
    static void skelMissile(Mobj& actor);
    static void skelWhoosh(Mobj& actor);
    static void skelFist(Mobj& actor);
    static void vileAttack(Mobj& actor);
    static void fatRaise(Mobj& actor);
    static void fatAttack1(Mobj& actor);
    static void fatAttack2(Mobj& actor);
    static void fatAttack3(Mobj& actor);
    static void skullAttack(Mobj& actor);
    static void betaSkullAttack(Mobj& actor);
    static void stop(Mobj& actor);
    static void painAttack(Mobj& actor);
    static void painDie(Mobj& actor);
    static void hoof(Mobj& actor);
    static void babyMetal(Mobj& actor); // xd
    static void metal(Mobj& actor);
    static void playerScream(Mobj& actor);
    static void vileStart(Mobj& actor);
    static void keenDie(Mobj& actor);
    static void die(Mobj& actor);
    static void detonate(Mobj& actor);
    static void mushroom(Mobj& actor);
    static void bossDeath(Mobj& actor);
    static void brainAwake(Mobj& actor);
    static void brainPain(Mobj& actor);
    static void brainScream(Mobj& actor);
    static void brainExplode(Mobj& actor);
    static void brainDie(Mobj& actor);
    static void brainSpit(Mobj& actor);
    static void spawnSound(Mobj& actor);
    static void spawnFly(Mobj& actor);
    static void spawn(Mobj& actor);
    static void turn(Mobj& actor);
    static void face(Mobj& actor);
    static void scratch(Mobj& actor);
    static void playSound(Mobj& actor);
    static void randomJump(Mobj& actor);
    static void lineEffect(Mobj& actor);
    static void spawnObject(Mobj& actor);
    static void monsterProjectile(Mobj& actor);
    static void monsterBulletAttack(Mobj& actor);
    static void monsterMeleeAttack(Mobj& actor);
    static void radiusDamage(Mobj& actor);
    static void noiseAlert(Mobj& actor);
    static void healChase(Mobj& actor);
    static void seekTracer(Mobj& actor);
    static void findTracer(Mobj& actor);
    static void clearTracer(Mobj& actor);
    static void jumpIfHealthBelow(Mobj& actor);
    static void jumpIfTargetInSight(Mobj& actor);
    static void jumpIfTargetCloser(Mobj& actor);
    static void jumpIfTracerInSight(Mobj& actor);
    static void jumpIfTracerCloser(Mobj& actor);
    static void jumpIfFlagsSet(Mobj& actor);
    static void addFlags(Mobj& actor);
    static void removeFlags(Mobj& actor);

private:
    void thinkInternal();
    void updateGpuData();

public:
    T_BEGIN(Mobj);

    Fixed x = 0, y = 0, z = 0;

    Mobj* snext = nullptr;
    Mobj** sprev = nullptr;

    Angle angle = 0;
    Spritenum spritenum = SPR_TROO;
    int frame = 0;

    Mobj* bnext = nullptr;
    Mobj** bprev = nullptr;

    Subsector* subsector = nullptr;
    uint32_t m_sectorIndex = 0;
    Fixed floorz = 0;
    Fixed ceilingz = 0;

    // killough 11/98: the lowest floor over all contacted Sectors.
    Fixed dropoffz = 0;

    // For movement checking.
    Fixed radius = 0;
    Fixed height = 0;

    // Momentums, used to update position.
    Fixed momx = 0;
    Fixed momy = 0;
    Fixed momz = 0;

    // If == validcount, already checked.
    int validcount = 0;

    MobjType type = DOOM_MT_ZERO;
    MobjInfo* info = (MobjInfo*)0x69; // &mobjinfo[mobj->type]

    int tics = 0; // state tic counter
    State* state = nullptr;
    uint64_t flags = 0;
    int intflags = 0; // killough 9/15/98: internal flags
    int health = 0;

    // Movement direction, movement generation (zig-zagging).
    short movedir = 0; // 0-7
    short movecount = 0; // when 0, select a new dir
    short strafecount = 0; // killough 9/8/98: monster strafing

    // Thing being chased/attacked (or NULL),
    // also the originator for missiles.
    MobjHandle target = nullptr;

    // Reaction time: if non 0, don't attack yet.
    // Used by player to freeze a bit after teleporting.
    short reactiontime = 0;

    // If >0, the current target will be chased no
    // matter what (even if shot by another object)
    short threshold = 0;

    // killough 9/9/98: How long a monster pursues a target.
    short pursuecount = 0;

    short gear = 0; // killough 11/98: used in torque simulation

    // Additional info record for player avatars only.
    // Only valid if type == MT_PLAYER
    Player* player = nullptr;

    // Player number last looked for.
    short lastlook = 0;

    // For nightmare respawn.
    Thing spawnpoint{};

    // Thing being chased/attacked for tracers.
    MobjHandle tracer = nullptr;

    // new field: last known enemy -- killough 2/15/98
    MobjHandle lastenemy = nullptr;

    // killough 8/2/98: friction properties part of sectors,
    // not objects -- removed friction properties from here
    // e6y: restored friction properties here
    // Friction values for the sector the object is in
    int friction = 0; // phares 3/17/98
    int movefactor = 0;

    // a linked list of sectors where this object appears
    SecNode* touching_sectorlist = nullptr; // phares 3/14/98

    Fixed PrevX = 0;
    Fixed PrevY = 0;
    Fixed PrevZ = 0;

    //e6y
    Angle pitch = 0; // orientation
    int index = 0;
    short patch_width = 0;

    int iden_nums = 0; // hi word stores thing num, low word identifier num

    // heretic
    int damage = 0; // For missiles
    uint64_t flags2 = 0; // Heretic & MBF21 flags
    Specialval special1; // Special info
    Specialval special2; // Special info

    // hexen
    Fixed floorclip = 0; // value to use for floor clipping
    int archiveNum = 0; // Identity during archive
    short tid = 0; // thing identifier
    int special = 0; // special
    int special_args[5] = {0}; // special arguments

    // zdoom
    Fixed gravity = 0;
    float alpha = 0;

    // misc
    byte color = 0;
    const byte* tranmap = nullptr;

    T_END(Mobj);

    LumpTexture floorpic; // contacted sec floorpic
    
    InstanceData m_gpuData{};
};

constexpr int MAXMOVE = (30 * FRACUNIT);

constexpr int ONFLOORZ = INT_MIN;
constexpr int ONCEILINGZ = INT_MAX;
constexpr int FLOATRANDZ = (INT_MAX - 1);

// Time interval for item respawning.
constexpr int ITEMQUESIZE = 128;

constexpr int FLOATSPEED = (FRACUNIT * 4);
constexpr int STOPSPEED = (FRACUNIT / 16);

// killough 11/98:
// For torque simulation:

constexpr int OVERDRIVE = 6;
constexpr int MAXGEAR = (OVERDRIVE + 16);

//
// Misc. mobj flags
//

// Call P_SpecialThing when touched.
constexpr uint64_t MF_SPECIAL = 0x0000000000000001ull;
// Blocks.
constexpr uint64_t MF_SOLID = 0x0000000000000002ull;
// Can be hit.
constexpr uint64_t MF_SHOOTABLE = 0x0000000000000004ull;
// Don't use the sector links (invisible but touchable).
constexpr uint64_t MF_NOSECTOR = 0x0000000000000008ull;
// Don't use the blocklinks (inert but displayable)
constexpr uint64_t MF_NOBLOCKMAP = 0x0000000000000010ull;

// Not to be activated by sound, deaf monster.
constexpr uint64_t MF_AMBUSH = 0x0000000000000020ull;
// Will try to attack right back.
constexpr uint64_t MF_JUSTHIT = 0x0000000000000040ull;
// Will take at least one step before attacking.
constexpr uint64_t MF_JUSTATTACKED = 0x0000000000000080ull;
// On level spawning (initial position),
//  hang from ceiling instead of stand on floor.
constexpr uint64_t MF_SPAWNCEILING = 0x0000000000000100ull;
// Don't apply gravity (every tic),
//  that is, object will float, keeping current height
//  or changing it actively.
constexpr uint64_t MF_NOGRAVITY = 0x0000000000000200ull;

// Movement flags.
// This allows jumps from high places.
constexpr uint64_t MF_DROPOFF = 0x0000000000000400ull;
// For players, will pick up items.
constexpr uint64_t MF_PICKUP = 0x0000000000000800ull;
// Player cheat. ???
constexpr uint64_t MF_NOCLIP = 0x0000000000001000ull;
// Player: keep info about sliding along walls.
constexpr uint64_t MF_SLIDE = 0x0000000000002000ull;
// Allow moves to any height, no gravity.
// For active floaters, e.g. cacodemons, pain elementals.
constexpr uint64_t MF_FLOAT = 0x0000000000004000ull;
// Don't cross lines
//   ??? or look at heights on teleport.
constexpr uint64_t MF_TELEPORT = 0x0000000000008000ull;
// Don't hit same species, explode on block.
// Player missiles as well as fireballs of various kinds.
constexpr uint64_t MF_MISSILE = 0x0000000000010000ull;
// Dropped by a demon, not level spawned.
// E.g. ammo clips dropped by dying former humans.
constexpr uint64_t MF_DROPPED = 0x0000000000020000ull;
// Use fuzzy draw (shadow demons or spectres),
//  temporary player invisibility powerup.
constexpr uint64_t MF_SHADOW = 0x0000000000040000ull;
// Flag: don't bleed when shot (use puff),
//  barrels and shootable furniture shall not bleed.
constexpr uint64_t MF_NOBLOOD = 0x0000000000080000ull;
// Don't stop moving halfway off a step,
//  that is, have dead bodies slide down all the way.
constexpr uint64_t MF_CORPSE = 0x0000000000100000ull;
// Floating to a height for a move, ???
//  don't auto float to target's height.
constexpr uint64_t MF_INFLOAT = 0x0000000000200000ull;

// On kill, count this enemy object
//  towards intermission kill total.
// Happy gathering.
constexpr uint64_t MF_COUNTKILL = 0x0000000000400000ull;

// On picking up, count this item object
//  towards intermission item total.
constexpr uint64_t MF_COUNTITEM = 0x0000000000800000ull;

// Special handling: skull in flight.
// Neither a cacodemon nor a missile.
constexpr uint64_t MF_SKULLFLY = 0x0000000001000000ull;

// Don't spawn this object
//  in death match mode (e.g. key cards).
constexpr uint64_t MF_NOTDMATCH = 0x0000000002000000ull;

// Player sprites in multiplayer modes are modified
//  using an internal color lookup table for re-indexing.
// If 0x4 0x8 or 0xc,
//  use a translation table for player colormaps
constexpr uint64_t MF_TRANSLATION = (uint64_t)(0x000000000c000000);
constexpr uint64_t MF_TRANSLATION1 = 0x0000000004000000ull;
constexpr uint64_t MF_TRANSLATION2 = 0x0000000008000000ull;
// Hmm ???.
constexpr uint64_t MF_TRANSSHIFT = 26;

constexpr uint64_t MF_UNUSED2 = 0x0000000010000000ull;
constexpr uint64_t MF_UNUSED3 = 0x0000000020000000ull;

// Translucent sprite?                                          // phares
constexpr uint64_t MF_TRANSLUCENT = 0x0000000040000000ull;

// this is free            0x0000000100000000ull

// these are greater than an int. That's why the flags below are now uint64_t

constexpr uint64_t MF_TOUCHY = 0x0000000100000000ull;
constexpr uint64_t MF_BOUNCES = 0x0000000200000000ull;
constexpr uint64_t MF_FRIEND = 0x0000000400000000ull;

constexpr uint64_t MF_RESSURECTED = 0x0000001000000000ull;
constexpr uint64_t MF_NO_DEPTH_TEST = 0x0000002000000000ull;
constexpr uint64_t MF_FOREGROUND = 0x0000004000000000ull;
constexpr uint64_t MF_PLAYERSPRITE = 0x0000008000000000ull;

// This actor not targetted when it hurts something else
constexpr uint64_t MF_NOTARGET = 0x0000010000000000ull;
// fly mode is active
constexpr uint64_t MF_FLY = 0x0000020000000000ull;

// hexen
constexpr uint64_t MF_ALTSHADOW = 0x0000040000000000ull; // alternate translucent draw
constexpr uint64_t MF_ICECORPSE = 0x0000080000000000ull; // a frozen corpse (for blasting)

// hexen_note: MF_TRANSLATION covers doom's (MF_TRANSLATION | MF_UNUSED2)

// --- mobj.flags2 ---

constexpr uint64_t MF2_LOGRAV = 0x00000001ull; // alternate gravity setting
constexpr uint64_t MF2_WINDTHRUST = 0x00000002ull; // gets pushed around by the wind
constexpr uint64_t MF2_FLOORBOUNCE = 0x00000004ull; // bounces off the floor
constexpr uint64_t MF2_THRUGHOST = 0x00000008ull; // missile will pass through ghosts
constexpr uint64_t MF2_FLY = 0x00000010ull; // fly mode is active
constexpr uint64_t MF2_FOOTCLIP = 0x00000020ull; // if feet are allowed to be clipped
constexpr uint64_t MF2_SPAWNFLOAT = 0x00000040ull; // spawn random float z
constexpr uint64_t MF2_NOTELEPORT = 0x00000080ull; // does not teleport
constexpr uint64_t MF2_RIP = 0x00000100ull; // missile rips through solid
constexpr uint64_t MF2_PUSHABLE = 0x00000200ull; // can be pushed by other moving
constexpr uint64_t MF2_SLIDE = 0x00000400ull; // slides against walls
constexpr uint64_t MF2_ONMOBJ = 0x00000800ull; // mobj is resting on top of another
constexpr uint64_t MF2_PASSMOBJ = 0x00001000ull; // Enable z block checking (pass over / under)
constexpr uint64_t MF2_CANNOTPUSH = 0x00002000ull; // cannot push other pushable mobjs
constexpr uint64_t MF2_FEETARECLIPPED = 0x00004000ull; // a mobj's feet are now being cut
constexpr uint64_t MF2_BOSS = 0x00008000ull; // mobj is a major boss
constexpr uint64_t MF2_FIREDAMAGE = 0x00010000ull; // does fire damage
constexpr uint64_t MF2_NODMGTHRUST = 0x00020000ull; // does not thrust target when
constexpr uint64_t MF2_TELESTOMP = 0x00040000ull; // mobj can stomp another
constexpr uint64_t MF2_FLOATBOB = 0x00080000ull; // use float bobbing z movement
constexpr uint64_t MF2_DONTDRAW = 0x00100000ull; // don't generate a vissprite

// mbf21
constexpr uint64_t MF2_SHORTMRANGE = 0x00200000ull; // has short missile range (archvile)
constexpr uint64_t MF2_DMGIGNORED = 0x00400000ull; // other things ignore its attacks (archvile)
constexpr uint64_t MF2_NORADIUSDMG = 0x00800000ull; // Doesn't take damage from blast radii
constexpr uint64_t MF2_FORCERADIUSDMG = 0x01000000ull; // Does radius damage to everything, no exceptions
constexpr uint64_t MF2_HIGHERMPROB = 0x02000000ull; // min prob. of miss. att. = 37.5% vs 22%
constexpr uint64_t MF2_RANGEHALF = 0x04000000ull; // use half actual distance for missile attack probability
constexpr uint64_t MF2_NOTHRESHOLD = 0x08000000ull; // has no target threshold
constexpr uint64_t MF2_MAP07BOSS1 = 0x10000000ull; // is a MAP07 boss type 1 (666)
constexpr uint64_t MF2_MAP07BOSS2 = 0x20000000ull; // is a MAP07 boss type 2 (667)
constexpr uint64_t MF2_E1M8BOSS = 0x40000000ull; // is an E1M8 boss
constexpr uint64_t MF2_E2M8BOSS = 0x80000000ull; // is an E2M8 boss
constexpr uint64_t MF2_E3M8BOSS = 0x0000000100000000ull; // is an E3M8 boss
constexpr uint64_t MF2_E4M6BOSS = 0x0000000200000000ull; // is an E4M6 boss
constexpr uint64_t MF2_E4M8BOSS = 0x0000000400000000ull; // is an E4M8 boss
constexpr uint64_t MF2_LONGMELEE = 0x0000000800000000ull; // has long melee range (revenant)
constexpr uint64_t MF2_FULLVOLSOUNDS = 0x0000001000000000ull; // full volume see / death sound

// hexen
constexpr uint64_t MF2_BLASTED = 0x0000002000000000ull; // missile will pass through ghosts
constexpr uint64_t MF2_IMPACT = 0x0000004000000000ull; // an MF_MISSILE mobj can activate SPAC_IMPACT
constexpr uint64_t MF2_PUSHWALL = 0x0000008000000000ull; // mobj can push walls
constexpr uint64_t MF2_MCROSS = 0x0000010000000000ull; // can activate monster cross lines
constexpr uint64_t MF2_PCROSS = 0x0000020000000000ull; // can activate projectile cross lines
constexpr uint64_t MF2_CANTLEAVEFLOORPIC = 0x0000040000000000ull; // stay within a certain floor type
constexpr uint64_t MF2_NONSHOOTABLE =
    0x0000080000000000ull; // mobj is totally non-shootable, but still considered solid
constexpr uint64_t MF2_INVULNERABLE = 0x0000100000000000ull; // mobj is invulnerable
constexpr uint64_t MF2_DORMANT = 0x0000200000000000ull; // thing is dormant
constexpr uint64_t MF2_ICEDAMAGE = 0x0000400000000000ull; // does ice damage
constexpr uint64_t MF2_SEEKERMISSILE = 0x0000800000000000ull; // is a seeker (for reflection)
constexpr uint64_t MF2_REFLECTIVE = 0x0001000000000000ull; // reflects missiles

// zdoom
constexpr uint64_t MF2_CANUSEWALLS = 0x0002000000000000ull; // can activate use lines
constexpr uint64_t MF2_COUNTSECRET = 0x0004000000000000ull; // picking up counts as a secret

constexpr int AMMO_GWND_WIMPY = 10;
constexpr int AMMO_GWND_HEFTY = 50;
constexpr int AMMO_CBOW_WIMPY = 5;
constexpr int AMMO_CBOW_HEFTY = 20;
constexpr int AMMO_BLSR_WIMPY = 10;
constexpr int AMMO_BLSR_HEFTY = 25;
constexpr int AMMO_SKRD_WIMPY = 20;
constexpr int AMMO_SKRD_HEFTY = 100;
constexpr int AMMO_PHRD_WIMPY = 1;
constexpr int AMMO_PHRD_HEFTY = 10;
constexpr int AMMO_MACE_WIMPY = 20;
constexpr int AMMO_MACE_HEFTY = 100;

}