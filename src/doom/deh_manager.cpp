#include "deh_manager.hpp"
#include "doom/info.hpp"
#include "doom/game.hpp"
#include "doom/strings.hpp"
#include "../utils.hpp"

#include <charconv>
#include <cstring>
#include <format>
#include <system_error>

namespace doom {

DehManager::DehManager(Game* game)
    : m_game(game) {
    m_blocks.emplace_back("Thing", [&](std::istream& stream, std::string_view line) { procThing(stream, line); });
    m_blocks.emplace_back("Frame", [&](std::istream& stream, std::string_view line) { procFrame(stream, line); });
    m_blocks.emplace_back("Pointer", [&](std::istream& stream, std::string_view line) { procPointer(stream, line); });
    m_blocks.emplace_back("Sound", [&](std::istream& stream, std::string_view line) { procSounds(stream, line); });
    m_blocks.emplace_back("Ammo", [&](std::istream& stream, std::string_view line) { procAmmo(stream, line); });
    m_blocks.emplace_back("Weapon", [&](std::istream& stream, std::string_view line) { procWeapon(stream, line); });
    m_blocks.emplace_back("Sprite", [&](std::istream& stream, std::string_view line) { procSprite(stream, line); });
    m_blocks.emplace_back("Cheat", [&](std::istream& stream, std::string_view line) { procCheat(stream, line); });
    m_blocks.emplace_back("Misc", [&](std::istream& stream, std::string_view line) { procMisc(stream, line); });
    m_blocks.emplace_back("Text", [&](std::istream& stream, std::string_view line) { procText(stream, line); });
    m_blocks.emplace_back("[STRINGS]", [&](std::istream& stream, std::string_view line) { procStrings(stream, line); });
    m_blocks.emplace_back("[PARS]", [&](std::istream& stream, std::string_view line) { procPars(stream, line); });
    m_blocks.emplace_back("[CODEPTR]",
                          [&](std::istream& stream, std::string_view line) { procBexCodePointers(stream, line); });
    m_blocks.emplace_back("[HELPER]",
                          [&](std::istream& stream, std::string_view line) { procHelperThing(stream, line); });
    m_blocks.emplace_back("[SPRITES]",
                          [&](std::istream& stream, std::string_view line) { procBexSprites(stream, line); });
    m_blocks.emplace_back("[SOUNDS]",
                          [&](std::istream& stream, std::string_view line) { procBexSounds(stream, line); });
    m_blocks.emplace_back("[MUSIC]", [&](std::istream& stream, std::string_view line) { procBexMusic(stream, line); });
    m_blocks.emplace_back(
        "", [&](std::istream& stream, std::string_view line) { /*spdlog::debug("unknown line {}", line);*/ });
}

void DehManager::processDehacked(std::istream& stream, bool isLump) {
    m_processed = true;

    if (m_dehCodeptr.empty()) {
        m_dehCodeptr.reserve(m_game->m_states.size());
        for (auto& state : m_game->m_states) {
            m_dehCodeptr.push_back(state.m_action);
        }
    }

    if (m_dehSpritenames.empty()) {
        m_dehSpritenames.reserve(m_game->m_spritenames.size());
        for (auto& name : m_game->m_spritenames) {
            m_dehSpritenames.push_back(name);
        }
    }

    if (m_dehSoundnames.empty()) {
        m_dehSoundnames.reserve(m_game->m_sfx.size());
        for (auto& name : m_game->m_sfx) {
            m_dehSoundnames.push_back(name.name);
        }
    }

    if (m_dehMusicnames.empty()) {
        m_dehMusicnames.reserve(m_game->m_music.size());
        for (auto& name : m_game->m_music) {
            m_dehMusicnames.push_back(name.name);
        }
    }

    if (m_mobjStartIndex == 0) {
        m_mobjStartIndex = m_game->m_mobjInfo.size();
    }

    auto spos = stream.tellg();
    size_t lastBlock = m_blocks.size() - 1;

    std::string lineStr;
    while (std::getline(stream, lineStr)) {
        std::string_view line(lineStr);

        if (!line.empty() && line.back() == '\r') line.remove_suffix(1);

        if (line.empty() || !line[0] || line[0] == '#' || line[0] == ' ') {
            continue;
        }

        if (line.starts_with("INCLUDE")) {
            bool old = m_noText;
            if (isLump) continue;

            std::string_view nextfile = line.substr(0, 7);
            if (nextfile.starts_with("NOTEXT")) {
                nextfile = trimLeft(nextfile.substr(0, 6));
                m_noText = true;
            }

            std::filesystem::path path = std::string(nextfile);
            std::ifstream file(path);
            processDehacked(file, false);
            m_noText = old;
        }

        std::function<void(std::istream&, std::string_view)> match = nullptr;
        for (size_t i = 0; i < m_blocks.size() - 1; i++) {
            auto& block = m_blocks[i];
            if (!line.starts_with(block.first)) continue;
            match = block.second;
            lastBlock = i;
            break;
        }

        if (!match) {
            if (lastBlock >= 10 && lastBlock < m_blocks.size() - 1) {
                match = m_blocks[lastBlock].second;
                stream.seekg(spos);
            } else {
                match = m_blocks.back().second;
            }
        }

        match(stream, line);
        spos = stream.tellg();
    }

    applyCompatibility();
}

static std::array<const char*, 33> s_mobjInfoFields = {
    "ID #", // .doomednum
    "Initial frame", // .spawnstate
    "Hit points", // .spawnhealth
    "First moving frame", // .seestate
    "Alert sound", // .seesound
    "Reaction time", // .reactiontime
    "Attack sound", // .attacksound
    "Injury frame", // .painstate
    "Pain chance", // .painchance
    "Pain sound", // .painsound
    "Close attack frame", // .meleestate
    "Far attack frame", // .missilestate
    "Death frame", // .deathstate
    "Exploding frame", // .xdeathstate
    "Death sound", // .deathsound
    "Speed", // .speed
    "Width", // .radius
    "Height", // .height
    "Mass", // .mass
    "Missile damage", // .damage
    "Action sound", // .activesound
    "Bits", // .flags
    "Bits2", // .flags
    "Respawn frame", // .raisestate
    "Dropped item", // .droppeditem

    // mbf21
    "Infighting group", // .infighting_group
    "Projectile group", // .projectile_group
    "Splash group", // .splash_group
    "MBF21 Bits", // .flags2
    "Rip sound", // .ripsound
    "Fast speed", // .altspeed
    "Melee range", // .meleerange

    // misc
    "Blood color" // .bloodcolor
};

// CPhipps - static const
static const FlagMap deh_mobjflags = {
    {"SPECIAL", MF_SPECIAL}, // call  P_Specialthing when touched
    {"SOLID", MF_SOLID}, // block movement
    {"SHOOTABLE", MF_SHOOTABLE}, // can be hit
    {"NOSECTOR", MF_NOSECTOR}, // invisible but touchable
    {"NOBLOCKMAP", MF_NOBLOCKMAP}, // inert but displayable
    {"AMBUSH", MF_AMBUSH}, // deaf monster
    {"JUSTHIT", MF_JUSTHIT}, // will try to attack right back
    {"JUSTATTACKED", MF_JUSTATTACKED}, // take at least 1 step before attacking
    {"SPAWNCEILING", MF_SPAWNCEILING}, // initially hang from ceiling
    {"NOGRAVITY", MF_NOGRAVITY}, // don't apply gravity during play
    {"DROPOFF", MF_DROPOFF}, // can jump from high places
    {"PICKUP", MF_PICKUP}, // will pick up items
    {"NOCLIP", MF_NOCLIP}, // goes through walls
    {"SLIDE", MF_SLIDE}, // keep info about sliding along walls
    {"FLOAT", MF_FLOAT}, // allow movement to any height
    {"TELEPORT", MF_TELEPORT}, // don't cross lines or look at heights
    {"MISSILE", MF_MISSILE}, // don't hit same species, explode on block
    {"DROPPED", MF_DROPPED}, // dropped, not spawned (like ammo clip)
    {"SHADOW", MF_SHADOW}, // use fuzzy draw like spectres
    {"NOBLOOD", MF_NOBLOOD}, // puffs instead of blood when shot
    {"CORPSE", MF_CORPSE}, // so it will slide down steps when dead
    {"INFLOAT", MF_INFLOAT}, // float but not to target height
    {"COUNTKILL", MF_COUNTKILL}, // count toward the kills total
    {"COUNTITEM", MF_COUNTITEM}, // count toward the items total
    {"SKULLFLY", MF_SKULLFLY}, // special handling for flying skulls
    {"NOTDMATCH", MF_NOTDMATCH}, // do not spawn in deathmatch

    // killough 10/98: TRANSLATION consists of 2 bits, not 1:

    {"TRANSLATION", MF_TRANSLATION1}, // for Boom bug-compatibility
    {"TRANSLATION1", MF_TRANSLATION1}, // use translation table for color (players)
    {"TRANSLATION2", MF_TRANSLATION2}, // use translation table for color (players)
    {"UNUSED1", MF_TRANSLATION2}, // unused bit # 1 -- For Boom bug-compatibility
    {"UNUSED2", MF_UNUSED2}, // unused bit # 2 -- For Boom compatibility
    {"UNUSED3", MF_UNUSED3}, // unused bit # 3 -- For Boom compatibility
    {"UNUSED4", MF_TRANSLUCENT}, // unused bit # 4 -- For Boom compatibility
    {"TRANSLUCENT", MF_TRANSLUCENT}, // apply translucency to sprite (BOOM)
    {"TOUCHY", MF_TOUCHY}, // dies on contact with solid objects (MBF)
    {"BOUNCES", MF_BOUNCES}, // bounces off floors, ceilings and maybe walls (MBF)
    {"FRIEND", MF_FRIEND}, // a friend of the player(s) (MBF)
};

static const FlagMap deh_mobjflags_standard = {
    {"SPECIAL", MF_SPECIAL}, // call  P_Specialthing when touched
    {"SOLID", MF_SOLID}, // block movement
    {"SHOOTABLE", MF_SHOOTABLE}, // can be hit
    {"NOSECTOR", MF_NOSECTOR}, // invisible but touchable
    {"NOBLOCKMAP", MF_NOBLOCKMAP}, // inert but displayable
    {"AMBUSH", MF_AMBUSH}, // deaf monster
    {"JUSTHIT", MF_JUSTHIT}, // will try to attack right back
    {"JUSTATTACKED", MF_JUSTATTACKED}, // take at least 1 step before attacking
    {"SPAWNCEILING", MF_SPAWNCEILING}, // initially hang from ceiling
    {"NOGRAVITY", MF_NOGRAVITY}, // don't apply gravity during play
    {"DROPOFF", MF_DROPOFF}, // can jump from high places
    {"PICKUP", MF_PICKUP}, // will pick up items
    {"NOCLIP", MF_NOCLIP}, // goes through walls
    {"SLIDE", MF_SLIDE}, // keep info about sliding along walls
    {"FLOAT", MF_FLOAT}, // allow movement to any height
    {"TELEPORT", MF_TELEPORT}, // don't cross lines or look at heights
    {"MISSILE", MF_MISSILE}, // don't hit same species, explode on block
    {"DROPPED", MF_DROPPED}, // dropped, not spawned (like ammo clip)
    {"SHADOW", MF_SHADOW}, // use fuzzy draw like spectres
    {"NOBLOOD", MF_NOBLOOD}, // puffs instead of blood when shot
    {"CORPSE", MF_CORPSE}, // so it will slide down steps when dead
    {"INFLOAT", MF_INFLOAT}, // float but not to target height
    {"COUNTKILL", MF_COUNTKILL}, // count toward the kills total
    {"COUNTITEM", MF_COUNTITEM}, // count toward the items total
    {"SKULLFLY", MF_SKULLFLY}, // special handling for flying skulls
    {"NOTDMATCH", MF_NOTDMATCH}, // do not spawn in deathmatch
    {"TRANSLATION1", MF_TRANSLATION1}, // use translation table for color (players)
    {"TRANSLATION2", MF_TRANSLATION2}, // use translation table for color (players)
    {"TOUCHY", MF_TOUCHY}, // dies on contact with solid objects (MBF)
    {"BOUNCES", MF_BOUNCES}, // bounces off floors, ceilings and maybe walls (MBF)
    {"FRIEND", MF_FRIEND}, // a friend of the player(s) (MBF)
    {"TRANSLUCENT", MF_TRANSLUCENT}, // apply translucency to sprite (BOOM)
};

static const FlagMap deh_mobjflags_mbf21 = {
    {"LOGRAV", MF2_LOGRAV}, // low gravity
    {"SHORTMRANGE", MF2_SHORTMRANGE}, // short missile range
    {"DMGIGNORED", MF2_DMGIGNORED}, // other things ignore its attacks
    {"NORADIUSDMG", MF2_NORADIUSDMG}, // doesn't take splash damage
    {"FORCERADIUSDMG", MF2_FORCERADIUSDMG}, // causes splash damage even if target immune
    {"HIGHERMPROB", MF2_HIGHERMPROB}, // higher missile attack probability
    {"RANGEHALF", MF2_RANGEHALF}, // use half distance for missile attack probability
    {"NOTHRESHOLD", MF2_NOTHRESHOLD}, // no targeting threshold
    {"LONGMELEE", MF2_LONGMELEE}, // long melee range
    {"BOSS", MF2_BOSS}, // full volume see / death sound + splash immunity
    {"MAP07BOSS1", MF2_MAP07BOSS1}, // Tag 666 "boss" on doom 2 map 7
    {"MAP07BOSS2", MF2_MAP07BOSS2}, // Tag 667 "boss" on doom 2 map 7
    {"E1M8BOSS", MF2_E1M8BOSS}, // E1M8 boss
    {"E2M8BOSS", MF2_E2M8BOSS}, // E2M8 boss
    {"E3M8BOSS", MF2_E3M8BOSS}, // E3M8 boss
    {"E4M6BOSS", MF2_E4M6BOSS}, // E4M6 boss
    {"E4M8BOSS", MF2_E4M8BOSS}, // E4M8 boss
    {"RIP", MF2_RIP}, // projectile rips through targets
    {"FULLVOLSOUNDS", MF2_FULLVOLSOUNDS}, // full volume see / death sound
};

static const FlagMap deh_weaponflags_mbf21 = {
    {"NOTHRUST", WPF_NOTHRUST}, // doesn't thrust Mobj's
    {"SILENT", WPF_SILENT}, // weapon is silent
    {"NOAUTOFIRE", WPF_NOAUTOFIRE}, // weapon won't autofire in A_WeaponReady
    {"FLEEMELEE", WPF_FLEEMELEE}, // monsters consider it a melee weapon
    {"AUTOSWITCHFROM", WPF_AUTOSWITCHFROM}, // can be switched away from when ammo is picked up
    {"NOAUTOSWITCHTO", WPF_NOAUTOSWITCHTO}, // cannot be switched to when ammo is picked up
};

// STATE - Dehacked block name = "Frame" and "Pointer"
// Usage: Frame nn
// Usage: Pointer nn (Frame nn)
// These are indexed separately, for lookup to the actual
// function pointers.  Here we'll take whatever Dehacked gives
// us and go from there.  The (Frame nn) after the pointer is the
// real place to put this value.  The "Pointer" value is an xref
// that Dehacked uses and is useless to us.
// * states are base zero and have a dummy #0 (TROO)

static const char* deh_state_fields[] = // CPhipps - static const*
    {
        "Sprite number", // .sprite (spritenum_t) // an enum
        "Sprite subnumber", // .frame (long)
        "Duration", // .tics (long)
        "Next frame", // .nextstate (statenum_t)
        // This is set in a separate "Pointer" block from Dehacked
        "Codep Frame", // pointer to first use of action (actionf_t)
        "Unknown 1", // .misc1 (long)
        "Unknown 2", // .misc2 (long)
        "Args1", // .args[0] (statearg_t)
        "Args2", // .args[1] (statearg_t)
        "Args3", // .args[2] (statearg_t)
        "Args4", // .args[3] (statearg_t)
        "Args5", // .args[4] (statearg_t)
        "Args6", // .args[5] (statearg_t)
        "Args7", // .args[6] (statearg_t)
        "Args8", // .args[7] (statearg_t)
        "MBF21 Bits", // .flags
};

static const FlagMap deh_stateflags_mbf21 = {
    {"SKILL5FAST", STATEF_SKILL5FAST}, // tics halve on nightmare skill
};

// AMMO - Dehacked block name = "Ammo"
// usage = Ammo n (name)
// Ammo information for the few types of ammo

static const char* deh_ammo[] = // CPhipps - static const*
    {
        "Max ammo", // maxammo[]
        "Per ammo" // clipammo[]
};

// WEAPONS - Dehacked block name = "Weapon"
// Usage: Weapon nn (name)
// Basically a list of frames and what kind of ammo (see above)it uses.

static const char* deh_weapon[] = // CPhipps - static const*
    {
        "Ammo type", // .ammo
        "Deselect frame", // .upstate
        "Select frame", // .downstate
        "Bobbing frame", // .readystate
        "Shooting frame", // .atkstate
        "Firing frame", // .flashstate
        "Ammo per shot", // .ammopershot [XA] new to mbf21
        "MBF21 Bits", // .flags
};

// CHEATS - Dehacked block name = "Cheat"
// Usage: Cheat 0
// Always uses a zero in the dehacked file, for consistency.  No meaning.
// These are just plain funky terms compared with id's
//
// killough 4/18/98: integrated into main cheat table now (see st_stuff.c)

// MISC - Dehacked block name = "Misc"
// Usage: Misc 0
// Always uses a zero in the dehacked file, for consistency.  No meaning.

static const char* deh_misc[] = // CPhipps - static const*
    {
        "Initial Health", // initial_health
        "Initial Bullets", // initial_bullets
        "Max Health", // maxhealth
        "Max Armor", // max_armor
        "Green Armor Class", // green_armor_class
        "Blue Armor Class", // blue_armor_class
        "Max Soulsphere", // max_soul
        "Soulsphere Health", // soul_health
        "Megasphere Health", // mega_health
        "God Mode Health", // god_health
        "IDFA Armor", // idfa_armor
        "IDFA Armor Class", // idfa_armor_class
        "IDKFA Armor", // idkfa_armor
        "IDKFA Armor Class", // idkfa_armor_class
        "BFG Cells/Shot", // BFGCELLS
        "Monsters Infight" // Unknown--not a specific number it seems, but
        // the logic has to be here somewhere or
        // it'd happen always
};

// TEXT - Dehacked block name = "Text"
// Usage: Text fromlen tolen
// Dehacked allows a bit of adjustment to the length (why?)

// BEX extension [CODEPTR]
// Usage: Start block, then each line is:
// FRAME nnn = PointerMnemonic

struct DehBexptr {
    StateFn cptr{}; // actual pointer to the subroutine
    // CPhipps - const*
    short argcount = 0; // [XA] number of mbf21 args this action uses, if any
    std::array<long, MAXSTATEARGS> default_args{}; // default values for mbf21 args
    short ti_flags = 0; // thing index on these args
};

constexpr int TI_MISC1 = 0x0001;
constexpr int TI_MISC2 = 0x0002;
constexpr int TI_ARGSSHIFT = 2;
constexpr int TI_ARGS1 = 0x0004;
constexpr int TI_ARGS2 = 0x0008;
constexpr int TI_ARGS3 = 0x0010;
constexpr int TI_ARGS4 = 0x0020;
constexpr int TI_ARGS5 = 0x0040;
constexpr int TI_ARGS6 = 0x0080;
constexpr int TI_ARGS7 = 0x0100;
constexpr int TI_ARGS8 = 0x0200;

static const ankerl::unordered_dense::map<std::string_view, DehBexptr> deh_bexptrs = {
    {"A_Light0", DehBexptr{.cptr{.pspFn = Player::light0}}},
    {"A_WeaponReady", DehBexptr{.cptr{.pspFn = Player::weaponReady}}},
    {"A_Lower", DehBexptr{.cptr{.pspFn = Player::lower}}},
    {"A_Raise", DehBexptr{.cptr{.pspFn = Player::raise}}},
    {"A_Punch", DehBexptr{.cptr{.pspFn = Player::punch}}},
    {"A_ReFire", DehBexptr{.cptr{.pspFn = Player::doRefire}}},
    {"A_FirePistol", DehBexptr{.cptr{.pspFn = Player::firePistol}}},
    {"A_Light1", DehBexptr{.cptr{.pspFn = Player::light1}}},
    {"A_FireShotgun", DehBexptr{.cptr{.pspFn = Player::fireShotgun}}},
    {"A_Light2", DehBexptr{.cptr{.pspFn = Player::light2}}},
    {"A_FireShotgun2", DehBexptr{.cptr{.pspFn = Player::fireShotgun2}}},
    {"A_CheckReload", DehBexptr{.cptr{.pspFn = Player::checkReload}}},
    {"A_OpenShotgun2", DehBexptr{.cptr{.pspFn = Player::openShotgun2}}},
    {"A_LoadShotgun2", DehBexptr{.cptr{.pspFn = Player::loadShotgun2}}},
    {"A_CloseShotgun2", DehBexptr{.cptr{.pspFn = Player::closeShotgun2}}},
    {"A_FireCGun", DehBexptr{.cptr{.pspFn = Player::fireCGun}}},
    {"A_GunFlash", DehBexptr{.cptr{.pspFn = Player::gunFlash}}},
    {"A_FireMissile", DehBexptr{.cptr{.pspFn = Player::fireMissile}}},
    {"A_Saw", DehBexptr{.cptr{.pspFn = Player::saw}}},
    {"A_FirePlasma", DehBexptr{.cptr{.pspFn = Player::firePlasma}}},
    {"A_BFGsound", DehBexptr{.cptr{.pspFn = Player::bfgSound}}},
    {"A_FireBFG", DehBexptr{.cptr{.pspFn = Player::fireBFG}}},
    {"A_BFGSpray", DehBexptr{.cptr{.mobjFn = Mobj::bfgSpray}}},
    {"A_Explode", DehBexptr{.cptr{.mobjFn = Mobj::explode}}},
    {"A_Pain", DehBexptr{.cptr{.mobjFn = Mobj::pain}}},
    {"A_PlayerScream", DehBexptr{.cptr{.mobjFn = Mobj::playerScream}}},
    {"A_Fall", DehBexptr{.cptr{.mobjFn = Mobj::fall}}},
    {"A_XScream", DehBexptr{.cptr{.mobjFn = Mobj::xScream}}},
    {"A_Look", DehBexptr{.cptr{.mobjFn = Mobj::look}}},
    {"A_Chase", DehBexptr{.cptr{.mobjFn = Mobj::chase}}},
    {"A_FaceTarget", DehBexptr{.cptr{.mobjFn = Mobj::faceTarget}}},
    {"A_PosAttack", DehBexptr{.cptr{.mobjFn = Mobj::posAttack}}},
    {"A_Scream", DehBexptr{.cptr{.mobjFn = Mobj::scream}}},
    {"A_SPosAttack", DehBexptr{.cptr{.mobjFn = Mobj::sPosAttack}}},
    {"A_VileChase", DehBexptr{.cptr{.mobjFn = Mobj::vileChase}}},
    {"A_VileStart", DehBexptr{.cptr{.mobjFn = Mobj::vileStart}}},
    {"A_VileTarget", DehBexptr{.cptr{.mobjFn = Mobj::vileTarget}}},
    {"A_VileAttack", DehBexptr{.cptr{.mobjFn = Mobj::vileAttack}}},
    {"A_StartFire", DehBexptr{.cptr{.mobjFn = Mobj::startFire}}},
    {"A_Fire", DehBexptr{.cptr{.mobjFn = Mobj::fire}}},
    {"A_FireCrackle", DehBexptr{.cptr{.mobjFn = Mobj::fireCrackle}}},
    {"A_Tracer", DehBexptr{.cptr{.mobjFn = Mobj::doTracer}}},
    {"A_SkelWhoosh", DehBexptr{.cptr{.mobjFn = Mobj::skelWhoosh}}},
    {"A_SkelFist", DehBexptr{.cptr{.mobjFn = Mobj::skelFist}}},
    {"A_SkelMissile", DehBexptr{.cptr{.mobjFn = Mobj::skelMissile}}},
    {"A_FatRaise", DehBexptr{.cptr{.mobjFn = Mobj::fatRaise}}},
    {"A_FatAttack1", DehBexptr{.cptr{.mobjFn = Mobj::fatAttack1}}},
    {"A_FatAttack2", DehBexptr{.cptr{.mobjFn = Mobj::fatAttack2}}},
    {"A_FatAttack3", DehBexptr{.cptr{.mobjFn = Mobj::fatAttack3}}},
    {"A_BossDeath", DehBexptr{.cptr{.mobjFn = Mobj::bossDeath}}},
    {"A_CPosAttack", DehBexptr{.cptr{.mobjFn = Mobj::cPosAttack}}},
    {"A_CPosRefire", DehBexptr{.cptr{.mobjFn = Mobj::cPosRefire}}},
    {"A_TroopAttack", DehBexptr{.cptr{.mobjFn = Mobj::troopAttack}}},
    {"A_SargAttack", DehBexptr{.cptr{.mobjFn = Mobj::sargAttack}}},
    {"A_HeadAttack", DehBexptr{.cptr{.mobjFn = Mobj::headAttack}}},
    {"A_BruisAttack", DehBexptr{.cptr{.mobjFn = Mobj::bruisAttack}}},
    {"A_SkullAttack", DehBexptr{.cptr{.mobjFn = Mobj::skullAttack}}},
    {"A_Metal", DehBexptr{.cptr{.mobjFn = Mobj::metal}}},
    {"A_SpidRefire", DehBexptr{.cptr{.mobjFn = Mobj::spidRefire}}},
    {"A_BabyMetal", DehBexptr{.cptr{.mobjFn = Mobj::babyMetal}}},
    {"A_BspiAttack", DehBexptr{.cptr{.mobjFn = Mobj::bspiAttack}}},
    {"A_Hoof", DehBexptr{.cptr{.mobjFn = Mobj::hoof}}},
    {"A_CyberAttack", DehBexptr{.cptr{.mobjFn = Mobj::cyberAttack}}},
    {"A_PainAttack", DehBexptr{.cptr{.mobjFn = Mobj::painAttack}}},
    {"A_PainDie", DehBexptr{.cptr{.mobjFn = Mobj::painDie}}},
    {"A_KeenDie", DehBexptr{.cptr{.mobjFn = Mobj::keenDie}}},
    {"A_BrainPain", DehBexptr{.cptr{.mobjFn = Mobj::brainPain}}},
    {"A_BrainScream", DehBexptr{.cptr{.mobjFn = Mobj::brainScream}}},
    {"A_BrainDie", DehBexptr{.cptr{.mobjFn = Mobj::brainDie}}},
    {"A_BrainAwake", DehBexptr{.cptr{.mobjFn = Mobj::brainAwake}}},
    {"A_BrainSpit", DehBexptr{.cptr{.mobjFn = Mobj::brainSpit}}},
    {"A_SpawnSound", DehBexptr{.cptr{.mobjFn = Mobj::spawnSound}}},
    {"A_SpawnFly", DehBexptr{.cptr{.mobjFn = Mobj::spawnFly}}},
    {"A_BrainExplode", DehBexptr{.cptr{.mobjFn = Mobj::brainExplode}}},
    {"A_Detonate", DehBexptr{.cptr{.mobjFn = Mobj::detonate}}}, // killough 8/9/98
    {"A_Mushroom", DehBexptr{.cptr{.mobjFn = Mobj::mushroom}}}, // killough 10/98
    {"A_Die", DehBexptr{.cptr{.mobjFn = Mobj::die}}}, // killough 11/98
    {"A_Spawn", DehBexptr{{.mobjFn = Mobj::spawn}, 0, {0}, TI_MISC1}}, // killough 11/98
    {"A_Turn", DehBexptr{.cptr{.mobjFn = Mobj::turn}}}, // killough 11/98
    {"A_Face", DehBexptr{.cptr{.mobjFn = Mobj::face}}}, // killough 11/98
    {"A_Scratch", DehBexptr{.cptr{.mobjFn = Mobj::scratch}}}, // killough 11/98
    {"A_PlaySound", DehBexptr{.cptr{.mobjFn = Mobj::playSound}}}, // killough 11/98
    {"A_RandomJump", DehBexptr{.cptr{.mobjFn = Mobj::randomJump}}}, // killough 11/98
    {"A_LineEffect", DehBexptr{.cptr{.mobjFn = Mobj::lineEffect}}}, // killough 11/98
    {"A_FireOldBFG", DehBexptr{.cptr{.pspFn = Player::fireOldBFG}}}, // killough 7/19/98: classic BFG firing function
    {"A_BetaSkullAttack", DehBexptr{}}, // killough 10/98: beta lost souls attacked different
    {"A_Stop", DehBexptr{.cptr{.mobjFn = Mobj::stop}}},
    // [XA] New mbf21 codepointers
    {"A_SpawnObject", DehBexptr{{.mobjFn = Mobj::spawnObject}, 8, {0}, TI_ARGS1}},
    {"A_MonsterProjectile", DehBexptr{{.mobjFn = Mobj::monsterProjectile}, 5, {0}, TI_ARGS1}},
    {"A_MonsterBulletAttack", DehBexptr{{.mobjFn = Mobj::monsterBulletAttack}, 5, {0, 0, 1, 3, 5}}},
    {"A_MonsterMeleeAttack", DehBexptr{{.mobjFn = Mobj::monsterMeleeAttack}, 4, {3, 8, 0, 0}}},
    {"A_RadiusDamage", DehBexptr{{.mobjFn = Mobj::radiusDamage}, 2}},
    {"A_NoiseAlert", DehBexptr{{.mobjFn = Mobj::noiseAlert}, 0}},
    {"A_HealChase", DehBexptr{{.mobjFn = Mobj::healChase}, 2}},
    {"A_SeekTracer", DehBexptr{{.mobjFn = Mobj::seekTracer}, 2}},
    {"A_FindTracer", DehBexptr{{.mobjFn = Mobj::findTracer}, 2, {0, 10}}},
    {"A_ClearTracer", DehBexptr{{.mobjFn = Mobj::clearTracer}, 0}},
    {"A_JumpIfHealthBelow", DehBexptr{{.mobjFn = Mobj::jumpIfHealthBelow}, 2}},
    {"A_JumpIfTargetInSight", DehBexptr{{.mobjFn = Mobj::jumpIfTargetInSight}, 2}},
    {"A_JumpIfTargetCloser", DehBexptr{{.mobjFn = Mobj::jumpIfTargetCloser}, 2}},
    {"A_JumpIfTracerInSight", DehBexptr{{.mobjFn = Mobj::jumpIfTracerInSight}, 2}},
    {"A_JumpIfTracerCloser", DehBexptr{{.mobjFn = Mobj::jumpIfTracerCloser}, 2}},
    {"A_JumpIfFlagsSet", DehBexptr{{.mobjFn = Mobj::jumpIfFlagsSet}, 3}},
    {"A_AddFlags", DehBexptr{{.mobjFn = Mobj::addFlags}, 2}},
    {"A_RemoveFlags", DehBexptr{{.mobjFn = Mobj::removeFlags}, 2}},
    {"A_WeaponProjectile", DehBexptr{{.pspFn = Player::weaponProjectile}, 5, {0}, TI_ARGS1}},
    {"A_WeaponBulletAttack", DehBexptr{{.pspFn = Player::weaponBulletAttack}, 5, {0, 0, 1, 5, 3}}},
    {"A_WeaponMeleeAttack", DehBexptr{{.pspFn = Player::weaponMeleeAttack}, 5, {2, 10, 1 * FRACUNIT, 0, 0}}},
    {"A_WeaponSound", DehBexptr{{.pspFn = Player::weaponSound}, 2}},
    {"A_WeaponAlert", DehBexptr{{.pspFn = Player::weaponAlert}, 0}},
    {"A_WeaponJump", DehBexptr{{.pspFn = Player::weaponJump}, 2}},
    {"A_ConsumeAmmo", DehBexptr{{.pspFn = Player::consumeAmmo}, 1}},
    {"A_CheckAmmo", DehBexptr{{.pspFn = Player::checkAmmo}, 2}},
    {"A_RefireTo", DehBexptr{{.pspFn = Player::refireTo}, 2}},
    {"A_NULL", DehBexptr{}},
    {"A_GunFlashTo", DehBexptr{{.pspFn = Player::gunFlashTo}, 2}}};

struct DehStrings {
    const char** ppstr = nullptr; // doubly indirect pointer to string
    const char* lookup = nullptr; // pointer to lookup string name
    const char* orig = nullptr;
};

static std::array<DehStrings, 293> s_dehStringLookup = {
    DehStrings{&s_PRESSKEY, "PRESSKEY"},
    {&s_PRESSYN, "PRESSYN"},
    {&s_QUITMSG, "QUITMSG"},
    {&s_QUITMSG1, "QUITMSG1"},
    {&s_QUITMSG2, "QUITMSG2"},
    {&s_QUITMSG3, "QUITMSG3"},
    {&s_QUITMSG4, "QUITMSG4"},
    {&s_QUITMSG5, "QUITMSG5"},
    {&s_QUITMSG6, "QUITMSG6"},
    {&s_QUITMSG7, "QUITMSG7"},
    {&s_QUITMSG8, "QUITMSG8"},
    {&s_QUITMSG9, "QUITMSG9"},
    {&s_QUITMSG10, "QUITMSG10"},
    {&s_QUITMSG11, "QUITMSG11"},
    {&s_QUITMSG12, "QUITMSG12"},
    {&s_QUITMSG13, "QUITMSG13"},
    {&s_QUITMSG14, "QUITMSG14"},
    {&s_QSAVESPOT, "QSAVESPOT"},
    {&s_SAVEDEAD, "SAVEDEAD"},
    {&s_NEWGAME, "NEWGAME"},
    {&s_RESTARTLEVEL, "RESTARTLEVEL"},
    {&s_NIGHTMARE, "NIGHTMARE"},
    {&s_SWSTRING, "SWSTRING"},
    {&s_MSGOFF, "MSGOFF"},
    {&s_MSGON, "MSGON"},
    {&s_NETEND, "NETEND"},
    {&s_ENDGAME, "ENDGAME"},
    {&s_DOSY, "DOSY"},
    {&s_DETAILHI, "DETAILHI"},
    {&s_DETAILLO, "DETAILLO"},
    {&s_GAMMALVL0, "GAMMALVL0"},
    {&s_GAMMALVL1, "GAMMALVL1"},
    {&s_GAMMALVL2, "GAMMALVL2"},
    {&s_GAMMALVL3, "GAMMALVL3"},
    {&s_GAMMALVL4, "GAMMALVL4"},
    {&s_EMPTYSTRING, "EMPTYSTRING"},
    {&s_GOTARMOR, "GOTARMOR"},
    {&s_GOTMEGA, "GOTMEGA"},
    {&s_GOTHTHBONUS, "GOTHTHBONUS"},
    {&s_GOTARMBONUS, "GOTARMBONUS"},
    {&s_GOTSTIM, "GOTSTIM"},
    {&s_GOTMEDINEED, "GOTMEDINEED"},
    {&s_GOTMEDIKIT, "GOTMEDIKIT"},
    {&s_GOTSUPER, "GOTSUPER"},
    {&s_GOTBLUECARD, "GOTBLUECARD"},
    {&s_GOTYELWCARD, "GOTYELWCARD"},
    {&s_GOTREDCARD, "GOTREDCARD"},
    {&s_GOTBLUESKUL, "GOTBLUESKUL"},
    {&s_GOTYELWSKUL, "GOTYELWSKUL"},
    {&s_GOTREDSKULL, "GOTREDSKULL"},
    {&s_GOTINVUL, "GOTINVUL"},
    {&s_GOTBERSERK, "GOTBERSERK"},
    {&s_GOTINVIS, "GOTINVIS"},
    {&s_GOTSUIT, "GOTSUIT"},
    {&s_GOTMAP, "GOTMAP"},
    {&s_GOTVISOR, "GOTVISOR"},
    {&s_GOTMSPHERE, "GOTMSPHERE"},
    {&s_GOTCLIP, "GOTCLIP"},
    {&s_GOTCLIPBOX, "GOTCLIPBOX"},
    {&s_GOTROCKET, "GOTROCKET"},
    {&s_GOTROCKBOX, "GOTROCKBOX"},
    {&s_GOTCELL, "GOTCELL"},
    {&s_GOTCELLBOX, "GOTCELLBOX"},
    {&s_GOTSHELLS, "GOTSHELLS"},
    {&s_GOTSHELLBOX, "GOTSHELLBOX"},
    {&s_GOTBACKPACK, "GOTBACKPACK"},
    {&s_GOTBFG9000, "GOTBFG9000"},
    {&s_GOTCHAINGUN, "GOTCHAINGUN"},
    {&s_GOTCHAINSAW, "GOTCHAINSAW"},
    {&s_GOTLAUNCHER, "GOTLAUNCHER"},
    {&s_GOTPLASMA, "GOTPLASMA"},
    {&s_GOTSHOTGUN, "GOTSHOTGUN"},
    {&s_GOTSHOTGUN2, "GOTSHOTGUN2"},
    {&s_PD_BLUEO, "PD_BLUEO"},
    {&s_PD_REDO, "PD_REDO"},
    {&s_PD_YELLOWO, "PD_YELLOWO"},
    {&s_PD_BLUEK, "PD_BLUEK"},
    {&s_PD_REDK, "PD_REDK"},
    {&s_PD_YELLOWK, "PD_YELLOWK"},
    {&s_PD_BLUEC, "PD_BLUEC"},
    {&s_PD_REDC, "PD_REDC"},
    {&s_PD_YELLOWC, "PD_YELLOWC"},
    {&s_PD_BLUES, "PD_BLUES"},
    {&s_PD_REDS, "PD_REDS"},
    {&s_PD_YELLOWS, "PD_YELLOWS"},
    {&s_PD_ANY, "PD_ANY"},
    {&s_PD_ALL3, "PD_ALL3"},
    {&s_PD_ALL6, "PD_ALL6"},
    {&s_GGSAVED, "GGSAVED"},
    {&s_HUSTR_MSGU, "HUSTR_MSGU"},
    {&s_HUSTR_E1M1, "HUSTR_E1M1"},
    {&s_HUSTR_E1M2, "HUSTR_E1M2"},
    {&s_HUSTR_E1M3, "HUSTR_E1M3"},
    {&s_HUSTR_E1M4, "HUSTR_E1M4"},
    {&s_HUSTR_E1M5, "HUSTR_E1M5"},
    {&s_HUSTR_E1M6, "HUSTR_E1M6"},
    {&s_HUSTR_E1M7, "HUSTR_E1M7"},
    {&s_HUSTR_E1M8, "HUSTR_E1M8"},
    {&s_HUSTR_E1M9, "HUSTR_E1M9"},
    {&s_HUSTR_E2M1, "HUSTR_E2M1"},
    {&s_HUSTR_E2M2, "HUSTR_E2M2"},
    {&s_HUSTR_E2M3, "HUSTR_E2M3"},
    {&s_HUSTR_E2M4, "HUSTR_E2M4"},
    {&s_HUSTR_E2M5, "HUSTR_E2M5"},
    {&s_HUSTR_E2M6, "HUSTR_E2M6"},
    {&s_HUSTR_E2M7, "HUSTR_E2M7"},
    {&s_HUSTR_E2M8, "HUSTR_E2M8"},
    {&s_HUSTR_E2M9, "HUSTR_E2M9"},
    {&s_HUSTR_E3M1, "HUSTR_E3M1"},
    {&s_HUSTR_E3M2, "HUSTR_E3M2"},
    {&s_HUSTR_E3M3, "HUSTR_E3M3"},
    {&s_HUSTR_E3M4, "HUSTR_E3M4"},
    {&s_HUSTR_E3M5, "HUSTR_E3M5"},
    {&s_HUSTR_E3M6, "HUSTR_E3M6"},
    {&s_HUSTR_E3M7, "HUSTR_E3M7"},
    {&s_HUSTR_E3M8, "HUSTR_E3M8"},
    {&s_HUSTR_E3M9, "HUSTR_E3M9"},
    {&s_HUSTR_E4M1, "HUSTR_E4M1"},
    {&s_HUSTR_E4M2, "HUSTR_E4M2"},
    {&s_HUSTR_E4M3, "HUSTR_E4M3"},
    {&s_HUSTR_E4M4, "HUSTR_E4M4"},
    {&s_HUSTR_E4M5, "HUSTR_E4M5"},
    {&s_HUSTR_E4M6, "HUSTR_E4M6"},
    {&s_HUSTR_E4M7, "HUSTR_E4M7"},
    {&s_HUSTR_E4M8, "HUSTR_E4M8"},
    {&s_HUSTR_E4M9, "HUSTR_E4M9"},
    {&s_HUSTR_1, "HUSTR_1"},
    {&s_HUSTR_2, "HUSTR_2"},
    {&s_HUSTR_3, "HUSTR_3"},
    {&s_HUSTR_4, "HUSTR_4"},
    {&s_HUSTR_5, "HUSTR_5"},
    {&s_HUSTR_6, "HUSTR_6"},
    {&s_HUSTR_7, "HUSTR_7"},
    {&s_HUSTR_8, "HUSTR_8"},
    {&s_HUSTR_9, "HUSTR_9"},
    {&s_HUSTR_10, "HUSTR_10"},
    {&s_HUSTR_11, "HUSTR_11"},
    {&s_HUSTR_12, "HUSTR_12"},
    {&s_HUSTR_13, "HUSTR_13"},
    {&s_HUSTR_14, "HUSTR_14"},
    {&s_HUSTR_15, "HUSTR_15"},
    {&s_HUSTR_16, "HUSTR_16"},
    {&s_HUSTR_17, "HUSTR_17"},
    {&s_HUSTR_18, "HUSTR_18"},
    {&s_HUSTR_19, "HUSTR_19"},
    {&s_HUSTR_20, "HUSTR_20"},
    {&s_HUSTR_21, "HUSTR_21"},
    {&s_HUSTR_22, "HUSTR_22"},
    {&s_HUSTR_23, "HUSTR_23"},
    {&s_HUSTR_24, "HUSTR_24"},
    {&s_HUSTR_25, "HUSTR_25"},
    {&s_HUSTR_26, "HUSTR_26"},
    {&s_HUSTR_27, "HUSTR_27"},
    {&s_HUSTR_28, "HUSTR_28"},
    {&s_HUSTR_29, "HUSTR_29"},
    {&s_HUSTR_30, "HUSTR_30"},
    {&s_HUSTR_31, "HUSTR_31"},
    {&s_HUSTR_32, "HUSTR_32"},
    {&s_HUSTR_33, "HUSTR_33"},
    {&s_PHUSTR_1, "PHUSTR_1"},
    {&s_PHUSTR_2, "PHUSTR_2"},
    {&s_PHUSTR_3, "PHUSTR_3"},
    {&s_PHUSTR_4, "PHUSTR_4"},
    {&s_PHUSTR_5, "PHUSTR_5"},
    {&s_PHUSTR_6, "PHUSTR_6"},
    {&s_PHUSTR_7, "PHUSTR_7"},
    {&s_PHUSTR_8, "PHUSTR_8"},
    {&s_PHUSTR_9, "PHUSTR_9"},
    {&s_PHUSTR_10, "PHUSTR_10"},
    {&s_PHUSTR_11, "PHUSTR_11"},
    {&s_PHUSTR_12, "PHUSTR_12"},
    {&s_PHUSTR_13, "PHUSTR_13"},
    {&s_PHUSTR_14, "PHUSTR_14"},
    {&s_PHUSTR_15, "PHUSTR_15"},
    {&s_PHUSTR_16, "PHUSTR_16"},
    {&s_PHUSTR_17, "PHUSTR_17"},
    {&s_PHUSTR_18, "PHUSTR_18"},
    {&s_PHUSTR_19, "PHUSTR_19"},
    {&s_PHUSTR_20, "PHUSTR_20"},
    {&s_PHUSTR_21, "PHUSTR_21"},
    {&s_PHUSTR_22, "PHUSTR_22"},
    {&s_PHUSTR_23, "PHUSTR_23"},
    {&s_PHUSTR_24, "PHUSTR_24"},
    {&s_PHUSTR_25, "PHUSTR_25"},
    {&s_PHUSTR_26, "PHUSTR_26"},
    {&s_PHUSTR_27, "PHUSTR_27"},
    {&s_PHUSTR_28, "PHUSTR_28"},
    {&s_PHUSTR_29, "PHUSTR_29"},
    {&s_PHUSTR_30, "PHUSTR_30"},
    {&s_PHUSTR_31, "PHUSTR_31"},
    {&s_PHUSTR_32, "PHUSTR_32"},
    {&s_THUSTR_1, "THUSTR_1"},
    {&s_THUSTR_2, "THUSTR_2"},
    {&s_THUSTR_3, "THUSTR_3"},
    {&s_THUSTR_4, "THUSTR_4"},
    {&s_THUSTR_5, "THUSTR_5"},
    {&s_THUSTR_6, "THUSTR_6"},
    {&s_THUSTR_7, "THUSTR_7"},
    {&s_THUSTR_8, "THUSTR_8"},
    {&s_THUSTR_9, "THUSTR_9"},
    {&s_THUSTR_10, "THUSTR_10"},
    {&s_THUSTR_11, "THUSTR_11"},
    {&s_THUSTR_12, "THUSTR_12"},
    {&s_THUSTR_13, "THUSTR_13"},
    {&s_THUSTR_14, "THUSTR_14"},
    {&s_THUSTR_15, "THUSTR_15"},
    {&s_THUSTR_16, "THUSTR_16"},
    {&s_THUSTR_17, "THUSTR_17"},
    {&s_THUSTR_18, "THUSTR_18"},
    {&s_THUSTR_19, "THUSTR_19"},
    {&s_THUSTR_20, "THUSTR_20"},
    {&s_THUSTR_21, "THUSTR_21"},
    {&s_THUSTR_22, "THUSTR_22"},
    {&s_THUSTR_23, "THUSTR_23"},
    {&s_THUSTR_24, "THUSTR_24"},
    {&s_THUSTR_25, "THUSTR_25"},
    {&s_THUSTR_26, "THUSTR_26"},
    {&s_THUSTR_27, "THUSTR_27"},
    {&s_THUSTR_28, "THUSTR_28"},
    {&s_THUSTR_29, "THUSTR_29"},
    {&s_THUSTR_30, "THUSTR_30"},
    {&s_THUSTR_31, "THUSTR_31"},
    {&s_THUSTR_32, "THUSTR_32"},
    {&s_AMSTR_FOLLOWON, "AMSTR_FOLLOWON"},
    {&s_AMSTR_FOLLOWOFF, "AMSTR_FOLLOWOFF"},
    {&s_AMSTR_GRIDON, "AMSTR_GRIDON"},
    {&s_AMSTR_GRIDOFF, "AMSTR_GRIDOFF"},
    {&s_AMSTR_MARKEDSPOT, "AMSTR_MARKEDSPOT"},
    {&s_AMSTR_MARKSCLEARED, "AMSTR_MARKSCLEARED"},
    {&s_STSTR_MUS, "STSTR_MUS"},
    {&s_STSTR_NOMUS, "STSTR_NOMUS"},
    {&s_STSTR_DQDON, "STSTR_DQDON"},
    {&s_STSTR_DQDOFF, "STSTR_DQDOFF"},
    {&s_STSTR_KFAADDED, "STSTR_KFAADDED"},
    {&s_STSTR_FAADDED, "STSTR_FAADDED"},
    {&s_STSTR_NCON, "STSTR_NCON"},
    {&s_STSTR_NCOFF, "STSTR_NCOFF"},
    {&s_STSTR_BEHOLD, "STSTR_BEHOLD"},
    {&s_STSTR_BEHOLDX, "STSTR_BEHOLDX"},
    {&s_STSTR_CHOPPERS, "STSTR_CHOPPERS"},
    {&s_STSTR_CLEV, "STSTR_CLEV"},
    {&s_STSTR_COMPON, "STSTR_COMPON"},
    {&s_STSTR_COMPOFF, "STSTR_COMPOFF"},
    {&s_E1TEXT, "E1TEXT"},
    {&s_E2TEXT, "E2TEXT"},
    {&s_E3TEXT, "E3TEXT"},
    {&s_E4TEXT, "E4TEXT"},
    {&s_C1TEXT, "C1TEXT"},
    {&s_C2TEXT, "C2TEXT"},
    {&s_C3TEXT, "C3TEXT"},
    {&s_C4TEXT, "C4TEXT"},
    {&s_C5TEXT, "C5TEXT"},
    {&s_C6TEXT, "C6TEXT"},
    {&s_P1TEXT, "P1TEXT"},
    {&s_P2TEXT, "P2TEXT"},
    {&s_P3TEXT, "P3TEXT"},
    {&s_P4TEXT, "P4TEXT"},
    {&s_P5TEXT, "P5TEXT"},
    {&s_P6TEXT, "P6TEXT"},
    {&s_T1TEXT, "T1TEXT"},
    {&s_T2TEXT, "T2TEXT"},
    {&s_T3TEXT, "T3TEXT"},
    {&s_T4TEXT, "T4TEXT"},
    {&s_T5TEXT, "T5TEXT"},
    {&s_T6TEXT, "T6TEXT"},
    {&s_CC_ZOMBIE, "CC_ZOMBIE"},
    {&s_CC_SHOTGUN, "CC_SHOTGUN"},
    {&s_CC_HEAVY, "CC_HEAVY"},
    {&s_CC_IMP, "CC_IMP"},
    {&s_CC_DEMON, "CC_DEMON"},
    {&s_CC_LOST, "CC_LOST"},
    {&s_CC_CACO, "CC_CACO"},
    {&s_CC_HELL, "CC_HELL"},
    {&s_CC_BARON, "CC_BARON"},
    {&s_CC_ARACH, "CC_ARACH"},
    {&s_CC_PAIN, "CC_PAIN"},
    {&s_CC_REVEN, "CC_REVEN"},
    {&s_CC_MANCU, "CC_MANCU"},
    {&s_CC_ARCH, "CC_ARCH"},
    {&s_CC_SPIDER, "CC_SPIDER"},
    {&s_CC_CYBER, "CC_CYBER"},
    {&s_CC_HERO, "CC_HERO"},
    {&bgflatE1, "BGFLATE1"},
    {&bgflatE2, "BGFLATE2"},
    {&bgflatE3, "BGFLATE3"},
    {&bgflatE4, "BGFLATE4"},
    {&bgflat06, "BGFLAT06"},
    {&bgflat11, "BGFLAT11"},
    {&bgflat20, "BGFLAT20"},
    {&bgflat30, "BGFLAT30"},
    {&bgflat15, "BGFLAT15"},
    {&bgflat31, "BGFLAT31"},
    {&bgcastcall, "BGCASTCALL"},
};

void DehManager::procThing(std::istream& stream, std::string_view line) {
    line.remove_prefix(5);
    line = trimLeft(line);
    int index;
    auto fcres = std::from_chars(line.data(), line.data() + line.size(), index);
    int internalIndex = translateMobjIndex(index) - 1;

    DehMobjInfo info = getDehMobjInfo(internalIndex);

    std::string lineStr;
    while (std::getline(stream, lineStr) && lineStr[0] && lineStr[0] != ' ') {
        std::string_view line(lineStr);

        if (!line.empty() && line.back() == '\r') line.remove_suffix(1);

        if (line.empty() || !line[0]) break;

        std::string_view key, strval;
        uint64_t val;
        int getDataRes = getData(line, key, val, &strval);

        if (!getDataRes) continue;

        for (size_t i = 0; i < s_mobjInfoFields.size(); i++) {
            const char* field = s_mobjInfoFields[i];
            if (svCaseCompare(key, field)) continue;

            if (!svCaseCompare(key, "MBF21 Bits")) {
                if (getDataRes == 1) {
                    val = translateBits(val, deh_mobjflags_mbf21);
                } else {
                    stringToFlags(strval, deh_mobjflags_mbf21);
                }
                info.m_info.m_flags2 = val;
            } else if (svCaseCompare(key, "Bits")) {
                setMobjInfoValue(internalIndex, i, val);
            } else if (getDataRes == 1) {
                val = getConvertedDEHBits(val);
                info.m_info.m_flags = val;
                info.editedBits = true;
            } else {
                val = stringToFlags(strval, deh_mobjflags);
                info.m_info.m_flags = val;
                info.editedBits = true;
            }

            break; // why is this not in the original code ?
        }
    }
}

int DehManager::getDehMobjIndex(int index) {
    if (index >= m_mobjStartIndex) {
        if (auto it = m_mobjIndexMap.find(index); it != m_mobjIndexMap.end()) {
            return it->second;
        }
        m_mobjIndexMap[index] = m_game->m_mobjInfo.size() + 1;
        return m_game->m_mobjInfo.size() + 1;
    }
    return index;
}

int DehManager::translateMobjIndex(int index) {
    return getDehMobjIndex(index - 1) + 1;
}

DehMobjInfo DehManager::getDehMobjInfo(int index) {
    if (index >= m_game->m_mobjInfo.size()) {
        m_game->m_mobjInfo.resize(index + 1);
    }
    if (index >= m_editedMobjinfoBits.size()) {
        m_editedMobjinfoBits.resize(index + 1);
    }

    return {m_game->m_mobjInfo[index], m_editedMobjinfoBits[index]};
}

DehState DehManager::getDehState(int index) {
    if (index >= m_game->m_states.size()) {
        size_t old = m_game->m_states.size();
        m_game->m_states.resize(index + 1);
        for (size_t i = old; i < m_game->m_states.size(); i++) {
            m_game->m_states[i].m_sprite = SPR_TROO;
            m_game->m_states[i].m_tics = -1;
            m_game->m_states[i].m_nextState = (Statenum)i;
        }
    }
    if (index >= m_dehCodeptr.size()) {
        m_dehCodeptr.resize(index + 1);
    }
    if (index >= m_definedCodeptrArgs.size()) {
        m_definedCodeptrArgs.resize(index + 1);
    }

    return {m_game->m_states[index], &m_dehCodeptr[index], m_definedCodeptrArgs[index]};
}

SfxInfo& DehManager::getDehSfx(int index) {
    if (index >= m_game->m_sfx.size()) {
        size_t old = m_game->m_sfx.size();
        m_game->m_sfx.resize(index + 1);
        for (size_t i = old; i < m_game->m_sfx.size(); i++) {
            m_game->m_sfx[i].priority = 127;
            m_game->m_sfx[i].pitch = -1;
        }
    }
    if (index >= m_sfxState.size()) {
        m_sfxState.resize(index + 1);
    }
    return m_game->m_sfx[index];
}

int DehManager::getData(std::string_view in,
                        std::string_view& outkey,
                        uint64_t& outValue,
                        std::string_view* outStrvalue) {
    int ret = 1;
    int64_t val = 0; // make this signed so from chars doesnt complain about - sign

    std::string_view key;
    std::string_view t(in);

    size_t i = 0;
    for (; i < 32; i++) {
        t.remove_prefix(1);
        if (t.empty() || t[0] == '=') break;
    }
    key = trimLeft(std::string_view(in.begin(), in.begin() + i));

    if (t.empty() || !t[0]) {
        ret = false;
    } else {
        t.remove_prefix(1);
        if (!t[0]) {
            val = 0;
            ret = false;
        }
        t = trimLeft(t);

        auto fcres = std::from_chars(t.data(), t.data() + t.size(), val);
        if (fcres.ec != std::errc{}) {
            val = 0;
            ret = 2;
        }
    }

    outValue = val;
    outkey = key;

    if (outStrvalue) *outStrvalue = t;

    return ret;
}

std::string_view DehManager::trimLeft(std::string_view sv) {
    while (!sv.empty() && std::isspace(static_cast<unsigned char>(sv.front()))) sv.remove_prefix(1);
    return sv;
}

std::string_view DehManager::trimRight(std::string_view sv) {
    while (!sv.empty() && std::isspace(sv.back())) sv.remove_suffix(1);
    return sv;
}

int DehManager::svCaseCompare(std::string_view a, std::string_view b) {
    if (m_game->m_prboomComp[PC_BOOM_DEH_PARSER].state && m_game->m_compLevel >= boom_compatibility_compatibility &&
        m_game->m_compLevel <= boom_202_compatibility) {
        return a.compare(b);
    } else {
        return ::utils::icompare(a, b);
    }
}

uint64_t DehManager::translateBits(uint64_t value, const FlagMap& map) {
    uint64_t res = 0;
    for (auto& flag : map) {
        if (value & 1) res |= flag.second;

        value >>= 1;
    }
    return res;
}

uint64_t DehManager::stringToFlags(std::string_view sv, const FlagMap& map) {
    uint64_t value = 0;

    while (!sv.empty()) {
        auto pos = sv.find_first_of(getBitsDelim());
        std::string_view token;

        if (pos == std::string_view::npos) {
            token = sv;
            sv = {};
        } else {
            token = sv.substr(0, pos);
            sv.remove_prefix(pos + 1);
        }

        if (auto it = map.find(token); it != map.end()) {
            value |= it->second;
        }
    }

    return value;
}

std::string_view DehManager::getBitsDelim() {
    if (m_game->m_prboomComp[PC_BOOM_DEH_PARSER].state && m_game->m_compLevel >= boom_compatibility_compatibility &&
        m_game->m_compLevel <= boom_202_compatibility) {
        return "+";
    } else {
        return ",+| \t\f\r";
    }
}

void DehManager::setMobjInfoValue(int mobjInfoIndex, int keyIndex, uint64_t value) {
    if (mobjInfoIndex >= m_game->m_mobjInfo.size() || mobjInfoIndex < 0) return;
    auto& mi = m_game->m_mobjInfo[mobjInfoIndex];
    switch (keyIndex) {
    case 0:
        mi.m_doomednum = (int)value;
        return;
    case 1:
        mi.m_spawnstate = (int)value;
        return;
    case 2:
        mi.m_spawnhealth = (int)value;
        return;
    case 3:
        mi.m_seestate = (int)value;
        return;
    case 4:
        mi.m_seesound = (int)value;
        return;
    case 5:
        mi.m_reactiontime = (int)value;
        return;
    case 6:
        mi.m_attacksound = (int)value;
        return;
    case 7:
        mi.m_painstate = (int)value;
        return;
    case 8:
        mi.m_painchance = (int)value;
        return;
    case 9:
        mi.m_painsound = (int)value;
        return;
    case 10:
        mi.m_meleestate = (int)value;
        return;
    case 11:
        mi.m_missilestate = (int)value;
        return;
    case 12:
        mi.m_deathstate = (int)value;
        return;
    case 13:
        mi.m_xdeathstate = (int)value;
        return;
    case 14:
        mi.m_deathsound = (int)value;
        return;
    case 15:
        mi.m_speed = (int)value;
        return;
    case 16:
        mi.m_radius = (int)value;
        return;
    case 17:
        mi.m_height = (int)value;
        return;
    case 18:
        mi.m_mass = (int)value;
        return;
    case 19:
        mi.m_damage = (int)value;
        return;
    case 20:
        mi.m_activesound = (int)value;
        return;
    case 21:
        mi.m_flags = value;
        return;
    // e6y
    // Correction of wrong processing of "Respawn frame" entry.
    // There is no more synch on http://www.doomworld.com/sda/dwdemo/w303-115.zip
    // (with correction in PIT_CheckThing)
    case 22:
        if (m_game->m_prboomComp[PC_FORCE_INCORRECT_PROCESSING_OF_RESPAWN_FRAME_ENTRY].state) {
            mi.m_raisestate = (int)value;
            return;
        }
        break;
    case 23:
        if (!m_game->m_prboomComp[PC_FORCE_INCORRECT_PROCESSING_OF_RESPAWN_FRAME_ENTRY].state) {
            mi.m_raisestate = (int)value;
            return;
        }
        break;
    case 24: // make it base zero (deh is 1-based)
        mi.m_droppeditem = MobjType(translateMobjIndex((int)value) - 1);
        return;

    // mbf21
    // custom groups count from the end of the vanilla list
    // -> no concern for clashes
    case 25:
        mi.m_infighting_group = (int)(value);
        if (mi.m_infighting_group < 0) {
            utils::abort("Infighting groups must be >= 0 (check your dehacked)");
        }
        mi.m_infighting_group = mi.m_infighting_group + IG_END;
        return;
    case 26:
        mi.m_projectile_group = (int)(value);
        if (mi.m_projectile_group < 0)
            mi.m_projectile_group = PG_GROUPLESS;
        else
            mi.m_projectile_group = mi.m_projectile_group + PG_END;
        return;
    case 27:
        mi.m_splash_group = (int)(value);
        if (mi.m_splash_group < 0) {
            utils::abort("Splash groups must be >= 0 (check your dehacked)");
        }
        mi.m_splash_group = mi.m_splash_group + SG_END;
        return;
    case 29:
        mi.m_ripsound = (int)value;
        return;
    case 30:
        mi.m_altspeed = (int)value;
        return;
    case 31:
        mi.m_meleerange = (int)value;
        return;

    // misc
    case 32:
        // mi.m_bloodcolor = V_BloodColor((int)value);
        mi.m_bloodcolor = value - 1;
        return;

    default:
        return;
    }
}

uint64_t DehManager::getConvertedDEHBits(uint64_t bits) {
    static const uint64_t bitMap[32] = {
        /* cf linuxdoom-1.10 p_mobj.h */
        MF_SPECIAL, // 0 Can be picked up - When touched the thing can be picked up.
        MF_SOLID, // 1 Obstacle - The thing is solid and will not let you (or others) pass through it
        MF_SHOOTABLE, // 2 Shootable - Can be shot.
        MF_NOSECTOR, // 3 Total Invisibility - Invisible, but can be touched
        MF_NOBLOCKMAP, // 4 Don't use the blocklinks (inert but displayable)
        MF_AMBUSH, // 5 Semi deaf - The thing is a deaf monster
        MF_JUSTHIT, // 6 In pain - Will try to attack right back after being hit
        MF_JUSTATTACKED, // 7 Steps before attack - Will take at least one step before attacking
        MF_SPAWNCEILING, // 8 Hangs from ceiling - When the level starts, this thing will be at ceiling height.
        MF_NOGRAVITY, // 9 No gravity - Gravity does not affect this thing
        MF_DROPOFF, // 10 Travels over cliffs - Monsters normally do not walk off ledges/steps they could not walk up. With this set they can walk off any height of cliff. Usually only used for flying monsters.
        MF_PICKUP, // 11 Pick up items - The thing can pick up gettable items.
        MF_NOCLIP, // 12 No clipping - Thing can walk through walls.
        MF_SLIDE, // 13 Slides along walls - Keep info about sliding along walls (don't really know much about this one).
        MF_FLOAT, // 14 Floating - Thing can move to any height
        MF_TELEPORT, // 15 Semi no clipping - Don't cross lines or look at teleport heights. (don't really know much about this one either).
        MF_MISSILE, // 16 Projectiles - Behaves like a projectile, explodes when hitting something that blocks movement
        MF_DROPPED, // 17 Disappearing weapon - Dropped, not spawned (like an ammo clip) I have not had much success in using this one.
        MF_SHADOW, // 18 Partial invisibility - Drawn like a spectre.
        MF_NOBLOOD, // 19 Puffs (vs. bleeds) - If hit will spawn bullet puffs instead of blood splats.
        MF_CORPSE, // 20 Sliding helpless - Will slide down steps when dead.
        MF_INFLOAT, // 21 No auto levelling - float but not to target height (?)
        MF_COUNTKILL, // 22 Affects kill % - counted as a killable enemy and affects percentage kills on level summary.
        MF_COUNTITEM, // 23 Affects item % - affects percentage items gathered on level summary.
        MF_SKULLFLY, // 24 Running - special handling for flying skulls.
        MF_NOTDMATCH, // 25 Not in deathmatch - do not spawn in deathmatch (like keys)
        MF_TRANSLATION1, // 26 Color 1 (grey / red)
        MF_TRANSLATION2, // 27 Color 2 (brown / red)
        // Convert bit 28 to MF_TOUCHY, not (MF_TRANSLATION1|MF_TRANSLATION2)
        // fixes bug #1576151 (part 1)
        MF_TOUCHY, // 28 - explodes on contact (MBF)
        MF_BOUNCES, // 29 - bounces off walls and floors (MBF)
        MF_FRIEND, // 30 - friendly monster helps players (MBF)
        MF_TRANSLUCENT // e6y: Translucency via dehacked/bex doesn't work without it
    };
    uint64_t shiftBits = bits;
    uint64_t convertedBits = 0;
    for (size_t i = 0; i < 32; i++) {
        if (shiftBits & 0x1) convertedBits |= bitMap[i];
        shiftBits >>= 1;
    }
    return convertedBits;
}

void DehManager::procFrame(std::istream& stream, std::string_view line) {
    line.remove_prefix(5);
    line = trimLeft(line);
    int index;
    auto fcres = std::from_chars(line.data(), line.data() + line.size(), index);

    DehState state = getDehState(index);

    std::string lineStr;
    while (std::getline(stream, lineStr) && lineStr[0] && lineStr[0] != ' ') {
        std::string_view line(lineStr);

        if (!line.empty() && line.back() == '\r') line.remove_suffix(1);

        if (line.empty() || !line[0]) break;

        std::string_view key, strval;
        uint64_t value;
        int getDataRes = getData(line, key, value, &strval);

        if (!svCaseCompare(key, deh_state_fields[0])) // Sprite number
        {
            state.m_state.m_sprite = (Spritenum)value;
        } else if (!svCaseCompare(key, deh_state_fields[1])) // Sprite subnumber
        {
            state.m_state.m_frame = (long)value; // long
        } else if (!svCaseCompare(key, deh_state_fields[2])) // Duration
        {
            state.m_state.m_tics = (long)value; // long
        } else if (!svCaseCompare(key, deh_state_fields[3])) // Next frame
        {
            state.m_state.m_nextState = (Statenum)value;
            if (state.m_state.m_nextState == S_DOGS_RUN3) {
                int a = 5;
            }
        } else if (!svCaseCompare(key, deh_state_fields[4])) // Codep frame (not set in Frame deh block)
        {
            /* nop */;
        } else if (!svCaseCompare(key, deh_state_fields[5])) // Unknown 1
        {
            state.m_state.m_misc1 = (long)value; // long
        } else if (!svCaseCompare(key, deh_state_fields[6])) // Unknown 2
        {
            state.m_state.m_misc2 = (long)value; // long
        } else if (!svCaseCompare(key, deh_state_fields[7])) // Args1
        {
            state.m_state.m_args[0] = (StateArg)value;
            state.m_definedCodeptrArgs |= (1 << 0);
        } else if (!svCaseCompare(key, deh_state_fields[8])) // Args2
        {
            state.m_state.m_args[1] = (StateArg)value;
            state.m_definedCodeptrArgs |= (1 << 1);
        } else if (!svCaseCompare(key, deh_state_fields[9])) // Args3
        {
            state.m_state.m_args[2] = (StateArg)value;
            state.m_definedCodeptrArgs |= (1 << 2);
        } else if (!svCaseCompare(key, deh_state_fields[10])) // Args4
        {
            state.m_state.m_args[3] = (StateArg)value;
            state.m_definedCodeptrArgs |= (1 << 3);
        } else if (!svCaseCompare(key, deh_state_fields[11])) // Args5
        {
            state.m_state.m_args[4] = (StateArg)value;
            state.m_definedCodeptrArgs |= (1 << 4);
        } else if (!svCaseCompare(key, deh_state_fields[12])) // Args6
        {
            state.m_state.m_args[5] = (StateArg)value;
            state.m_definedCodeptrArgs |= (1 << 5);
        } else if (!svCaseCompare(key, deh_state_fields[13])) // Args7
        {
            state.m_state.m_args[6] = (StateArg)value;
            state.m_definedCodeptrArgs |= (1 << 6);
        } else if (!svCaseCompare(key, deh_state_fields[14])) // Args8
        {
            state.m_state.m_args[7] = (StateArg)value;
            state.m_definedCodeptrArgs |= (1 << 7);
        } else if (!svCaseCompare(key, deh_state_fields[15])) // MBF21 Bits
        {
            if (getDataRes == 1) {
                value = translateBits(value, deh_stateflags_mbf21);
            } else {
                value = 0;

                while (!strval.empty()) {
                    auto pos = strval.find_first_of(getBitsDelim());
                    std::string_view token;

                    if (pos == std::string_view::npos) {
                        token = strval;
                        strval = {};
                    } else {
                        token = strval.substr(0, pos);
                        strval.remove_prefix(pos + 1);
                    }

                    if (auto it = deh_stateflags_mbf21.find(token); it != deh_stateflags_mbf21.end()) {
                        value |= it->second;
                    }
                }
            }

            state.m_state.m_flags = value;
        }
    }
}

void DehManager::procPointer(std::istream& stream, std::string_view line) {
    line.remove_prefix(7);
    line = trimLeft(line);
    int index;
    auto fcres = std::from_chars(line.data(), line.data() + line.size(), index);
    int internalIndex = translateMobjIndex(index) - 1;

    DehState state = getDehState(internalIndex);

    std::string lineStr;
    while (std::getline(stream, lineStr) && lineStr[0] && lineStr[0] != ' ') {
        std::string_view line(lineStr);

        if (!line.empty() && line.back() == '\r') line.remove_suffix(1);

        if (line.empty() || !line[0]) break;

        std::string_view key, strval;
        uint64_t value;
        int getDataRes = getData(line, key, value, &strval);

        if (!getDataRes) continue;

        DehState ptrState = getDehState(value);

        if (!svCaseCompare(key, deh_state_fields[4])) {
            state.m_state.m_action = *ptrState.m_codeptr;
        }
    }
}

void DehManager::procSounds(std::istream& stream, std::string_view line) {
    line.remove_prefix(6);
    line = trimLeft(line);
    int index;
    auto fcres = std::from_chars(line.data(), line.data() + line.size(), index);

    SfxInfo& sfx = m_game->m_sfx[index];

    std::string lineStr;
    while (std::getline(stream, lineStr) && lineStr[0] && lineStr[0] != ' ') {
        std::string_view line(lineStr);

        if (!line.empty() && line.back() == '\r') line.remove_suffix(1);

        if (line.empty() || !line[0]) break;

        std::string_view key, strval;
        uint64_t value;
        int getDataRes = getData(line, key, value, &strval);

        if (!getDataRes) continue;

        if (!svCaseCompare(key, "Offset"))
            ; // ignored
        else if (!svCaseCompare(key, "Zero/One"))
            ; // ignored
        else if (!svCaseCompare(key, "Value"))
            sfx.priority = (int)value;
        else if (!svCaseCompare(key, "Zero 1"))
            ; // ignored
        else if (!svCaseCompare(key, "Zero 2"))
            sfx.pitch = (int)value;
        else if (!svCaseCompare(key, "Zero 3"))
            ;
        else if (!svCaseCompare(key, "Zero 4"))
            ; // ignored
        else if (!svCaseCompare(key, "Neg. One 1"))
            ; // ignored
        else if (!svCaseCompare(key, "Neg. One 2"))
            ; // ignored
    }
}

void DehManager::procAmmo(std::istream& stream, std::string_view line) {
    line.remove_prefix(4);
    line = trimLeft(line);
    int index;
    auto fcres = std::from_chars(line.data(), line.data() + line.size(), index);

    std::string lineStr;
    while (std::getline(stream, lineStr) && lineStr[0] && lineStr[0] != ' ') {
        std::string_view line(lineStr);

        if (!line.empty() && line.back() == '\r') line.remove_suffix(1);

        if (line.empty() || !line[0]) break;

        std::string_view key, strval;
        uint64_t value;
        int getDataRes = getData(line, key, value, &strval);

        if (!getDataRes) continue;

        if (!svCaseCompare(key, deh_ammo[0])) // Max ammo
            m_game->m_maxAmmo[index] = (int)value;
        else if (!svCaseCompare(key, deh_ammo[1])) // Per ammo
            m_game->m_clipAmmo[index] = (int)value;
    }
}

void DehManager::procWeapon(std::istream& stream, std::string_view line) {
    line.remove_prefix(6);
    line = trimLeft(line);
    int index;
    auto fcres = std::from_chars(line.data(), line.data() + line.size(), index);

    auto& info = m_game->m_weaponInfo[index];

    std::string lineStr;
    while (std::getline(stream, lineStr) && lineStr[0] && lineStr[0] != ' ') {
        std::string_view line(lineStr);

        if (!line.empty() && line.back() == '\r') line.remove_suffix(1);

        if (line.empty() || !line[0]) break;

        std::string_view key, strval;
        uint64_t value;
        int getDataRes = getData(line, key, value, &strval);

        if (!getDataRes) continue;

        if (!svCaseCompare(key, deh_weapon[0])) // Ammo type
        {
            if (!m_game->isRaven() && value == 5) value = am_noammo;
            info.ammo = (AmmoType)value;
        } else if (!svCaseCompare(key, deh_weapon[1])) // Deselect frame
            info.upstate = (int)value;
        else if (!svCaseCompare(key, deh_weapon[2])) // Select frame
            info.downstate = (int)value;
        else if (!svCaseCompare(key, deh_weapon[3])) // Bobbing frame
            info.readystate = (int)value;
        else if (!svCaseCompare(key, deh_weapon[4])) // Shooting frame
            info.atkstate = (int)value;
        else if (!svCaseCompare(key, deh_weapon[5])) // Firing frame
            info.flashstate = (int)value;
        else if (!svCaseCompare(key, deh_weapon[6])) // Ammo per shot
        {
            info.ammopershot = (int)value;
            info.intflags |= WIF_ENABLEAPS;
        } else if (!svCaseCompare(key, deh_weapon[7])) // MBF21 Bits
        {
            if (getDataRes == 1) {
                value = translateBits(value, deh_weaponflags_mbf21);
            } else {
                value = 0;

                while (!strval.empty()) {
                    auto pos = strval.find_first_of(getBitsDelim());
                    std::string_view token;

                    if (pos == std::string_view::npos) {
                        token = strval;
                        strval = {};
                    } else {
                        token = strval.substr(0, pos);
                        strval.remove_prefix(pos + 1);
                    }

                    if (auto it = deh_weaponflags_mbf21.find(token); it != deh_weaponflags_mbf21.end()) {
                        value |= it->second;
                    }
                }
            }

            info.flags = value;
        }
    }
}

void DehManager::procSprite(std::istream& stream, std::string_view line) {
    line.remove_prefix(6);
    int index;
    auto fcres = std::from_chars(line.data(), line.data() + line.size(), index);

    std::string lineStr;
    while (std::getline(stream, lineStr) && lineStr[0] && lineStr[0] != ' ') {
        std::string_view line(lineStr);

        if (!line.empty() && line.back() == '\r') line.remove_suffix(1);

        line = trimLeft(line);

        if (line.empty() || !line[0]) break;
    }
}

void DehManager::procMisc(std::istream& stream, std::string_view line) {
    std::string lineStr;
    while (std::getline(stream, lineStr) && lineStr[0] && lineStr[0] != ' ') {
        std::string_view line(lineStr);

        if (!line.empty() && line.back() == '\r') line.remove_suffix(1);

        line = trimLeft(line);

        if (line.empty() || !line[0]) break;

        std::string_view key, strval;
        uint64_t value;
        int getDataRes = getData(line, key, value, &strval);

        if (!getDataRes) continue;

        if (!svCaseCompare(key, deh_misc[0])) // Initial Health
            m_game->m_initialHealth = (int)value;
        else if (!svCaseCompare(key, deh_misc[1])) // Initial Bullets
            m_game->m_initialBullets = (int)value;
        else if (!svCaseCompare(key, deh_misc[2])) // Max Health
        {
            m_isDehMaxHealth = true;
            m_dehMaxHealth = (int)value; //e6y
        } else if (!svCaseCompare(key, deh_misc[3])) // Max Armor
            m_game->m_maxArmor = (int)value;
        else if (!svCaseCompare(key, deh_misc[4])) // Green Armor Class
            m_game->m_greenArmorClass = (int)value;
        else if (!svCaseCompare(key, deh_misc[5])) // Blue Armor Class
            m_game->m_blueArmorClass = (int)value;
        else if (!svCaseCompare(key, deh_misc[6])) // Max Soulsphere
        {
            m_isDehMaxSoul = true;
            m_dehMaxSoul = (int)value; //e6y
        } else if (!svCaseCompare(key, deh_misc[7])) // Soulsphere Health
            m_game->m_soulHealth = (int)value;
        else if (!svCaseCompare(key, deh_misc[8])) // Megasphere Health
        {
            m_isDehMegaHealth = true;
            m_dehMegaHealth = (int)value; //e6y
        } else if (!svCaseCompare(key, deh_misc[9])) // God Mode Health
            m_game->m_godHealth = (int)value;
        else if (!svCaseCompare(key, deh_misc[10])) // IDFA Armor
            m_game->m_idfaArmor = (int)value;
        else if (!svCaseCompare(key, deh_misc[11])) // IDFA Armor Class
            m_game->m_idfaArmorClass = (int)value;
        else if (!svCaseCompare(key, deh_misc[12])) // IDKFA Armor
            m_game->m_idkfaArmor = (int)value;
        else if (!svCaseCompare(key, deh_misc[13])) // IDKFA Armor Class
            m_game->m_idkfaArmorClass = (int)value;
        else if (!svCaseCompare(key, deh_misc[14])) // BFG Cells/Shot
        {
            m_game->m_weaponInfo[wp_bfg].ammopershot = m_game->m_bfgCells = (int)value;
            m_bfgCellsModified = true;
        } else if (!svCaseCompare(key, deh_misc[15])) // Monsters Infight
        {
            // e6y: Dehacked support - monsters infight
            if (value == 202)
                m_game->m_monstersInfight = 0;
            else if (value == 221)
                m_game->m_monstersInfight = 1;

            /* No such switch in DOOM - nop */ //e6y ;
        }
    }
}

void DehManager::procText(std::istream& stream, std::string_view line) {
    if (m_noText) {
        std::string lineStr;
        while (std::getline(stream, lineStr) && lineStr[0] && lineStr[0] != ' ') {}
        return;
    }

    line.remove_prefix(6);
    line = trimLeft(line);
    int fromlen, tolen;
    auto fcres = std::from_chars(line.data(), line.data() + line.size(), fromlen);
    line.remove_prefix(line.length() - std::strlen(fcres.ptr));
    fcres = std::from_chars(line.data(), line.data() + line.size(), tolen);

    std::string inbuffer;
    inbuffer.reserve(fromlen + tolen);

    char c;
    while (inbuffer.size() < fromlen + tolen && stream.get(c)) {
        if (c != '\r') inbuffer.push_back(c);
    }

    bool found = false;
    int i;
    // if the from and to are 4, this may be a sprite rename.  Check it
    // against the array and process it as such if it matches.  Remember
    // that the original names are (and should remain) uppercase.
    // Future: this will be from a separate [SPRITES] block.
    if (fromlen == 4 && tolen == 4) {
        i = getDehSpriteIndex(inbuffer.c_str());

        if (i >= 0) {
            m_game->m_spritenames[i] = inbuffer.substr(fromlen);
            found = true;
        }
    }

    if (!found && fromlen < 7 && tolen < 7) // lengths of music and sfx are 6 or shorter
    {
        int usedlen = (fromlen < tolen) ? fromlen : tolen;
        // if (fromlen != tolen)
        //     deh_log("Warning: Mismatched lengths from=%d, to=%d, used %d\n", fromlen, tolen, usedlen);

        i = getDehSFXIndex(inbuffer.c_str(), (size_t)fromlen);
        if (i >= 0) {
            // deh_log("Changing name of sfx from %s to %*s\n", S_sfx[i].name, usedlen, &inbuffer[fromlen]);

            m_game->m_sfx[i].name = std::format("ds{}", inbuffer.substr(fromlen));
            found = true;
        } else {
            i = getDehMusicIndex(inbuffer.c_str(), (size_t)fromlen);
            if (i >= 0) {
                // deh_log("Changing name of music from %s to %*s\n", S_music[i].name, usedlen, &inbuffer[fromlen]);

                m_game->m_music[i].name = inbuffer.substr(fromlen);
                found = true;
            }
        }
    }

    if (!found) // Nothing we want to handle here--see if strings can deal with it.
    {
        std::string line2;
        if ((size_t)fromlen <= inbuffer.length()) {
            line2 = inbuffer.substr(fromlen);
            inbuffer.resize(fromlen - 1);
        }

        procStringSub({}, inbuffer, line2);
    }
}

bool icompare_pred(unsigned char a, unsigned char b) {
    return std::tolower(a) == std::tolower(b);
}

bool icompare(std::string const& a, std::string const& b) {
    if (a.length() == b.length()) {
        return std::equal(b.begin(), b.end(), a.begin(), icompare_pred);
    } else {
        return false;
    }
}

int DehManager::getDehSpriteIndex(const char* key) {
    if (m_sprnamesState.size() != m_game->m_spritenames.size()) {
        m_sprnamesState.resize(m_game->m_spritenames.size());
    }

    for (size_t i = 0; i < m_game->m_spritenames.size(); i++) {
        if (!m_game->m_spritenames[i].empty() && !icompare(m_game->m_spritenames[i], key) && !m_sprnamesState[i]) {
            m_sprnamesState[i] = true; // sprite has been edited
            return i;
        }
    }
    return -1;
}

int DehManager::getDehSFXIndex(const char* key, size_t length) {
    if (m_sfxState.size() != m_game->m_sfx.size()) {
        m_sfxState.resize(m_game->m_sfx.size());
    }

    for (size_t i = 1; i < m_game->m_sfx.size(); ++i)
        if (!m_game->m_sfx[i].name.empty() && m_game->m_sfx[i].name.substr(2).size() == length &&
            !icompare(m_game->m_sfx[i].name.substr(2), std::string(key, length)) && !m_sfxState[i]) {
            m_sfxState[i] = true; // sfx has been edited
            return i;
        }

    return -1;
}

int DehManager::getDehMusicIndex(const char* key, size_t length) {
    if (m_musicState.size() != m_game->m_music.size()) {
        m_musicState.resize(m_game->m_music.size());
    }

    for (size_t i = 1; i < m_game->m_music.size(); ++i)
        if (!m_game->m_music[i].name.empty() && m_game->m_music[i].name.size() == length &&
            !icompare(m_game->m_music[i].name, std::string(key, length)) && !m_musicState[i]) {
            m_musicState[i] = true; // music has been edited
            return i;
        }

    return -1;
}

void DehManager::procTodo(std::istream& stream, std::string_view line) {
    std::string lineStr;
    while (std::getline(stream, lineStr) && lineStr[0] && lineStr[0] != ' ') {
        std::string_view line(lineStr);

        if (!line.empty() && line.back() == '\r') line.remove_suffix(1);

        if (line[0] == '#') continue;

        line = trimLeft(line);
        if (line.empty() || !line[0]) break;
    }
}

void DehManager::procBexCodePointers(std::istream& stream, std::string_view line) {
    std::string lineStr;
    while (std::getline(stream, lineStr) && lineStr[0] && lineStr[0] != ' ') {
        std::string_view line(lineStr);

        if (!line.empty() && line.back() == '\r') line.remove_suffix(1);

        line = trimLeft(line);

        if (line.empty() || !line[0]) break;

        if (!line.starts_with("FRAME")) {
            return;
        }

        int indexnum;
        std::string key;
        key.resize(32);
        std::string mnemonic;
        mnemonic.resize(32);

        std::string igiveup(line);

        if ((3 != sscanf(igiveup.c_str(), "%s %i = %s", key.data(), &indexnum, mnemonic.data())) ||
            (icompare(key, "FRAME")) || indexnum < 0) {
            return; // early return
        }

        key = "A_";
        key += trimRight(trimLeft(mnemonic));
        key.resize(strlen(key.c_str()));

        DehState state = getDehState(indexnum);

        if (auto it = deh_bexptrs.find(key); it != deh_bexptrs.end()) {
            state.m_state.m_action = it->second.cptr;
        }
    }
}

void DehManager::procBexSprites(std::istream& stream, std::string_view line) {
    std::string lineStr;
    while (std::getline(stream, lineStr) && lineStr[0] && lineStr[0] != ' ') {
        std::string_view line(lineStr);

        if (!line.empty() && line.back() == '\r') line.remove_suffix(1);

        line = trimLeft(line);

        if (line.empty() || !line[0]) break;

        if (line[0] == '#') continue;

        std::string_view key, strval;
        uint64_t value;
        int getDataRes = getData(line, key, value, &strval);

        if (!getDataRes) continue;

        if (strval.length() != 4) continue;

        int match = getOriginalSpriteIndex(key);
        if (match >= 0) {
            m_game->m_spritenames[match] = std::string(strval);
        }
    }
}

void DehManager::procBexSounds(std::istream& stream, std::string_view line) {
    std::string lineStr;
    while (std::getline(stream, lineStr) && lineStr[0] && lineStr[0] != ' ') {
        std::string_view line(lineStr);

        if (!line.empty() && line.back() == '\r') line.remove_suffix(1);

        line = trimLeft(line);

        if (line.empty() || !line[0]) break;

        if (line[0] == '#') continue;

        std::string_view key, strval;
        uint64_t value;
        int getDataRes = getData(line, key, value, &strval);

        if (!getDataRes) continue;

        if (strval.length() != 6) continue;

        int match = getOriginalSfxIndex(key);
        if (match >= 0) {
            getDehSfx(match).name = "ds" + std::string(strval);
        }
    }
}

void DehManager::procBexMusic(std::istream& stream, std::string_view line) {
    std::string lineStr;
    while (std::getline(stream, lineStr) && lineStr[0] && lineStr[0] != ' ') {
        std::string_view line(lineStr);

        if (!line.empty() && line.back() == '\r') line.remove_suffix(1);

        line = trimLeft(line);

        if (line.empty() || !line[0]) break;

        if (line[0] == '#') continue;

        std::string_view key, strval;
        uint64_t value;
        int getDataRes = getData(line, key, value, &strval);

        if (!getDataRes) continue;

        if (strval.length() != 6) continue;

        int match = getOriginalMusicIndex(key);
        if (match >= 0) {
            m_game->m_music[match].name = std::string(strval);
        }
    }
}

void DehManager::applyCompatibility() {
    int comp_max = (m_game->m_compLevel == doom_12_compatibility ? 199 : 200);

    m_game->m_maxSoul = (m_isDehMaxSoul ? m_dehMaxSoul : comp_max);
    m_game->m_megaHealth = (m_isDehMegaHealth ? m_dehMegaHealth : comp_max);

    if (m_game->m_comp[comp_maxhealth]) {
        m_game->m_maxHealth = 100;
        m_game->m_maxHealthBonus = (m_isDehMaxHealth ? m_dehMaxHealth : comp_max);
    } else {
        m_game->m_maxHealth = (m_isDehMaxHealth ? m_dehMaxHealth : 100);
        m_game->m_maxHealthBonus = m_game->m_maxHealth * 2;
    }

    if (m_game->isRaven()) return;

    if (MT_SKULL >= m_editedMobjinfoBits.size()) {
        m_editedMobjinfoBits.resize(MT_SKULL + 1);
    }

    if (!m_editedMobjinfoBits[MT_SKULL]) {
        if (m_game->m_compLevel == doom_12_compatibility)
            m_game->m_mobjInfo[MT_SKULL].m_flags |= (MF_COUNTKILL);
        else
            m_game->m_mobjInfo[MT_SKULL].m_flags &= ~(MF_COUNTKILL);
    }

    // deh_changeCompTranslucency();
}

int DehManager::getOriginalSpriteIndex(std::string_view key) {
    std::string_view key4 = key;
    while (key.size() > 4) key.remove_suffix(1);

    for (size_t i = 0; i < m_dehSpritenames.size(); i++) {
        if (!svCaseCompare(key4, m_dehSpritenames[i])) {
            return i;
        }
    }

    for (char c : key) {
        if (!std::isdigit(c)) return -1;
    }

    int res;
    std::from_chars(key.data(), key.data() + key.size(), res);

    if (res >= m_game->m_spritenames.size()) {
        m_game->m_spritenames.resize(res + 1);
    }
    if (res >= m_sprnamesState.size()) {
        m_sprnamesState.resize(res + 1);
    }

    return res;
}

int DehManager::getOriginalSfxIndex(std::string_view key) {
    std::string_view key6 = key;
    while (key.size() > 6) key.remove_suffix(1);

    for (size_t i = 0; i < m_dehSoundnames.size(); i++) {
        if (!svCaseCompare(key6, m_dehSoundnames[i])) {
            return i;
        }
    }

    for (char c : key) {
        if (!std::isdigit(c)) return -1;
    }

    int res;
    std::from_chars(key.data(), key.data() + key.size(), res);

    if (res >= m_game->m_sfx.size()) {
        m_game->m_sfx.resize(res + 1);
    }
    if (res >= m_sfxState.size()) {
        m_sfxState.resize(res + 1);
    }

    return res;
}

int DehManager::getOriginalMusicIndex(std::string_view key) {
    std::string_view key6 = key;
    while (key.size() > 6) key.remove_suffix(1);

    for (size_t i = 0; i < m_dehSoundnames.size(); i++) {
        if (!svCaseCompare(key6, m_dehSoundnames[i])) {
            return i;
        }
    }

    return -1;
}

static DehBexptr s_nullBexptr = {nullptr};

void DehManager::postProcessDehacked() {
    // sanity-check bfgcells and bfg ammopershot
    if (m_bfgCellsModified && m_game->m_weaponInfo[wp_bfg].intflags & WIF_ENABLEAPS &&
        m_game->m_bfgCells != m_game->m_weaponInfo[wp_bfg].ammopershot)
        utils::abort("Mismatch between bfgcells and bfg ammo per shot modifications! Check your dehacked.");

    if (m_processed) {
        for (int i = 0; i < m_game->m_states.size(); i++) {
            auto& state = m_game->m_states[i];
            DehBexptr bexptrMatch = s_nullBexptr;

            std::string name;

            for (auto& dehBexptr : deh_bexptrs) {
                if (state.m_action.mobjFn == dehBexptr.second.cptr.mobjFn ||
                    state.m_action.pspFn == dehBexptr.second.cptr.pspFn) {
                    bexptrMatch = dehBexptr.second;
                    name = dehBexptr.first;
                    break;
                }
            }

            // ensure states don't use more mbf21 args than their
            // action pointer expects, for future-proofing's sake
            int j;
            for (j = MAXSTATEARGS - 1; j >= bexptrMatch.argcount; j--)
                if (state.m_args[j] != 0) {
                    utils::abort(
                        std::format("Action {} on state {} expects no more than {} nonzero args ({} found). Check your "
                                    "dehacked.",
                                    name,
                                    i,
                                    bexptrMatch.argcount,
                                    j + 1));
                }

            // replace unset fields with default values
            for (; j >= 0; j--)
                if (!(m_definedCodeptrArgs[i] & (1 << j))) state.m_args[j] = bexptrMatch.default_args[j];

            // State arguments that refer to thing indices need to be translated
            if (bexptrMatch.ti_flags) {
                short args_i;
                short ti_flags = bexptrMatch.ti_flags;

                if (ti_flags & TI_MISC1) state.m_misc1 = translateMobjIndex(state.m_misc1);

                if (ti_flags & TI_MISC2) state.m_misc2 = translateMobjIndex(state.m_misc2);

                ti_flags >>= TI_ARGSSHIFT;
                for (args_i = 0; args_i < MAXSTATEARGS; ++args_i)
                    if (ti_flags & (1 << args_i)) state.m_args[args_i] = translateMobjIndex(state.m_args[args_i]);
            }

            // Flags specifications aren't cross-port consistent -> must translate / mask bits
            if (bexptrMatch.cptr.mobjFn == Mobj::addFlags || bexptrMatch.cptr.mobjFn == Mobj::removeFlags) {
                state.m_args[0] = translateBits(state.m_args[0], deh_mobjflags_standard);
                state.m_args[1] = translateBits(state.m_args[1], deh_mobjflags_mbf21);
            } else if (bexptrMatch.cptr.mobjFn == Mobj::jumpIfFlagsSet) {
                state.m_args[1] = translateBits(state.m_args[1], deh_mobjflags_standard);
                state.m_args[2] = translateBits(state.m_args[2], deh_mobjflags_mbf21);
            }
        }
    }

    m_definedCodeptrArgs.clear();
    m_dehCodeptr.clear();
    m_dehSpritenames.clear();
    m_sprnamesState.clear();
    m_dehSoundnames.clear();
    m_sfxState.clear();
    m_musicState.clear();
    m_dehMusicnames.clear();
    m_editedMobjinfoBits.clear();
}

void DehManager::procHelperThing(std::istream& stream, std::string_view line) {
    std::string lineStr;
    while (std::getline(stream, lineStr) && lineStr[0] && lineStr[0] != ' ') {
        std::string_view line(lineStr);

        if (!line.empty() && line.back() == '\r') line.remove_suffix(1);

        line = trimLeft(line);

        if (line.empty() || !line[0]) break;

        std::string_view key, strval;
        uint64_t value;
        int getDataRes = getData(line, key, value, &strval);

        if (!getDataRes) continue;

        std::string_view key4 = key;
        while (key.size() > 4) key.remove_suffix(1);

        if (!svCaseCompare(key, "type")) {
            m_helperThing = translateMobjIndex(value);
        }
    }
}

bool DehManager::procStringSub(std::string_view key, std::string_view lookfor, const std::string& newstring) {
    for (auto& entry : s_dehStringLookup) {
        if (entry.orig == nullptr) entry.orig = *entry.ppstr;

        const bool found =
            !lookfor.empty() ? !utils::icompare(entry.orig, lookfor) : !utils::icompare(entry.lookup, key);

        if (!found) continue;

        char* dst;
        *entry.ppstr = dst = strdup(newstring.c_str());

        const char* src = *entry.ppstr;
        while (*src) {
            if (*src == '\\' && (src[1] == 'n' || src[1] == 'N')) {
                *dst++ = '\n';
                src += 2;
            } else {
                *dst++ = *src++;
            }
        }

        *dst = '\0';

        return true;
    }

    return false;
}

void DehManager::procStrings(std::istream& stream, std::string_view line) {
    std::string_view key;
    std::string_view strval;
    uint64_t value = 0;

    std::string holdstring;

    if (line.empty()) return;

    std::string lineStr;

    while (std::getline(stream, lineStr)) {
        if (!lineStr.empty() && lineStr.back() == '\r') lineStr.pop_back();

        if (!lineStr.empty() && lineStr.front() == '#') continue;

        std::string_view current(lineStr);

        current = trimLeft(current);

        // if (!*inbuffer && !*holdstring) break;
        if (current.empty() && holdstring.empty()) break;

        if (holdstring.empty()) {
            if (!getData(current, key, value, &strval)) continue;

            holdstring += trimLeft(strval);
        } else {
            holdstring += trimLeft(current);
        }

        holdstring = trimRight(holdstring);

        if (!holdstring.empty() && holdstring.back() == '\\') {
            holdstring.pop_back();
            continue;
        }

        if (!holdstring.empty()) {
            procStringSub(key, {}, holdstring);
            holdstring.clear();
        }
    }
}

void DehManager::procPars(std::istream& stream, std::string_view line) {
    if (line.empty()) return;

    std::string key;
    int indexnum = 0;

    {
        std::istringstream iss{std::string(line)};
        iss >> key >> indexnum;
    }

    std::string lineStr;

    while (std::getline(stream, lineStr)) {
        if (!lineStr.empty() && lineStr.back() == '\r') lineStr.pop_back();

        std::string_view current(lineStr);

        current = trimLeft(current);

        if (current.empty()) break;

        std::string lower(current);
        std::transform(lower.begin(), lower.end(), lower.begin(), [](unsigned char c) { return std::tolower(c); });

        int episode = 0;
        int level = 0;
        int partime = 0;

        std::istringstream iss(lower);

        std::string par;
        iss >> par;

        if (par != "par") continue;

        if (iss >> episode >> level >> partime) {
            // par E M TIME
            if (episode < 1 || episode > 3 || level < 1 || level > 9) {
                continue;
            }

            m_game->m_mapInfoManager.m_pars[episode][level] = partime;
            m_game->m_mapInfoManager.m_dehPars = true;
        } else {
            iss.clear();
            iss.str(lower);

            iss >> par;

            if (!(iss >> level >> partime)) continue;

            // par MAP TIME
            if (level < 1 || level > 32) continue;

            m_game->m_mapInfoManager.m_cpars[level - 1] = partime;
            m_game->m_mapInfoManager.m_dehPars = true;
        }
    }
}

void DehManager::procCheat(std::istream& stream, std::string_view line) {
    if (line.empty()) return;

    std::string_view key;
    std::string_view strval;
    uint64_t value = 0;

    std::string lineStr;

    while (std::getline(stream, lineStr)) {
        if (!lineStr.empty() && lineStr.back() == '\r') lineStr.pop_back();

        std::string_view current(lineStr);

        current = trimLeft(current);

        if (current.empty()) break;

        if (!getData(current, key, value, &strval)) {
            continue;
        }

        for (auto& cheat : m_game->m_cheatsManager.m_cheats) {
            if (!cheat.deh_cheat) continue;

            if (!utils::icompare(key, cheat.deh_cheat)) continue;

            // Replace 0xFF padding with string terminators by truncating.
            std::string newCheat(strval);

            auto pos = newCheat.find(static_cast<char>(0xFF));
            if (pos != std::string::npos) newCheat.resize(pos);

            std::string_view cheatView = trimLeft(newCheat);

            // if (m_applyDehCheats && !m_noCheats) {
            cheat.cheat = std::string(cheatView);
            // }

            break;
        }
    }
}

}