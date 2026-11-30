#pragma once

#include "args.hpp"
#include "defs.hpp"
#include "doom/camera.hpp"
#include "doom/cheats_manager.hpp"
#include "doom/deh_manager.hpp"
#include "doom/demo/demo_manager.hpp"
#include "doom/episode.hpp"
#include "doom/event.hpp"
#include "doom/intermission.hpp"
#include "doom/finale.hpp"
#include "doom/mapinfo/mapinfo_manager.hpp"
#include "doom/message_manager.hpp"
#include "doom/musinfo.hpp"
#include "doom/rewind_manager.hpp"
#include "doom/ticcmd_builder.hpp"
#include "doom/type.hpp"
#include "doom/info.hpp"
#include "doom/items.hpp"
#include "doom/map.hpp"
#include "doom/map_format.hpp"
#include "doom/play/play_manager.hpp"
#include "doom/random.hpp"
#include "doom/skill_info.hpp"
#include "engine/core/input.hpp"
#include "player.hpp"
#include "stat.hpp"
#include "wad/wad.hpp"

namespace doom {

static constexpr double DOOM_DT = 1.0 / 35.0;
static constexpr glm::uvec2 NO_DIRTY_SIDEDEFS = glm::uvec2{std::numeric_limits<uint32_t>::max(), std::numeric_limits<uint32_t>::min()};

constexpr int MAX_PLAYER_STARTS = 8;
constexpr int BASETHRESHOLD = 100;
constexpr int NUMCOLORMAPS = 32;
constexpr int INVERSECOLORMAP = 32;
constexpr int BONUSADD = 6;
constexpr int MAXCHICKENHEALTH = 30;
constexpr int MAXMORPHHEALTH = 30;

using SlopeDivFn = int (*)(unsigned int num, unsigned int den);

struct TicVars {
    Fixed frac = 0;
};

struct PrBoomComp {
    unsigned int minver = 0;
    unsigned int maxver = 0;
    bool state = 0;
    int arg_id = 0;
};

struct PlayingSound {
    Sound m_sound{};
    bool m_looping = false;
    int m_loopTime = 0;
    int m_volume = 0;
    int m_priority = 127;
    SoundOrigin* m_origin = nullptr;
    std::shared_ptr<Mobj> m_keepAliveRef = nullptr;
};

enum {
    PC_MONSTER_AVOID_HAZARDS,
    PC_REMOVE_SLIME_TRAILS,
    PC_NO_DROPOFF,
    PC_TRUNCATED_SECTOR_SPECIALS,
    PC_BOOM_BRAINAWAKE,
    PC_PRBOOM_FRICTION,
    PC_REJECT_PAD_WITH_FF,
    PC_FORCE_LXDOOM_DEMO_COMPATIBILITY,
    PC_ALLOW_SSG_DIRECT,
    PC_TREAT_NO_CLIPPING_THINGS_AS_NOT_BLOCKING,
    PC_FORCE_INCORRECT_PROCESSING_OF_RESPAWN_FRAME_ENTRY,
    PC_FORCE_CORRECT_CODE_FOR_3_KEYS_DOORS_IN_MBF,
    PC_UNINITIALIZE_CRUSH_FIELD_FOR_STAIRS,
    PC_FORCE_BOOM_FINDNEXTHIGHESTFLOOR,
    PC_ALLOW_SKY_TRANSFER_IN_BOOM,
    PC_APPLY_GREEN_ARMOR_CLASS_TO_ARMOR_BONUSES,
    PC_APPLY_BLUE_ARMOR_CLASS_TO_MEGASPHERE,
    PC_FORCE_INCORRECT_BOBBING_IN_BOOM,
    PC_BOOM_DEH_PARSER,
    PC_MBF_REMOVE_THINKER_IN_KILLMOBJ,
    PC_DO_NOT_INHERIT_FRIENDLYNESS_FLAG_ON_SPAWN,
    PC_DO_NOT_USE_MISC12_FRAME_PARAMETERS_IN_A_MUSHROOM,
    PC_APPLY_MBF_CODEPOINTERS_TO_ANY_COMPLEVEL,
    PC_RESET_MONSTERSPAWNER_PARAMS_AFTER_LOADING,
    PC_MAX
};

struct LeaveData {
    int map = 0;
    int position = 0;
    int flags = 0;
    Angle angle = 0;
};

class Game {
public:
    Game(Input& input);

    void tick(bool paused);
    void loadMap(int episode, int map, bool newGame, bool reborn);
    void loadMap(wad::Map& map, bool newGame, bool reborn);
    void playerReborn(int player);
    void initSpriteDefs();
    void initSounds();
    void resetWalkcam();
    void interpolateView(Player* player, Fixed frac);
    void resetViewInterpolation();
    void checkPitch(signed int* pitch);
    void reloadDefaults();
    void compatibility();
    void e6yCompatibility();
    void startSound(SoundOrigin* origin, int sfxId, int loopTimeout = 0);
    void startLineSound(Linedef* line, SoundOrigin* origin, int sfxId, int loopTimeout = 0);
    void startSectorSound(Sector* sector, int sfxId, int loopTimeout = 0);
    void startVoidSound(int sfxId, int loopTimeout = 0);
    void startSoundAtVolume(SoundOrigin* origin, int sfxId, int volume, int loopTimeout = 0);
    void spawnBrainTargets();
    void loadMapInfo();
    void initSkills(std::span<SkillInfo> original);
    void
    addEpisode(const std::string& mapLump, const std::string& name, const std::string& picName, char key, bool vanilla);
    void addOriginalEpisodes();
    void setGameSkill(int skill);
    void exitLevel(int position);
    void secretExitLevel(int position);
    void worldDone();
    void startFinale();
    void playSong(int episode, int map, bool looping = true, bool heretic = false);
    void playSong(MusicEnum song, bool looping = true);
    bool playSong(const std::string& lumpname, bool looping = true);
    void stopSong();
    void stopSounds();

    Subsector* pointInSubsector(Fixed x, Fixed y);
    Sector* pointInSector(Fixed x, Fixed y) { return pointInSubsector(x, y)->sector; };

    bool allowIncompatibility() const { return !m_demoRecording && !m_demoPlayback; }
    bool hasCompatibility() const { return m_compLevel <= boom_compatibility_compatibility; }
    bool hasDemoCompatibility() const { return m_compLevel < boom_compatibility_compatibility; }
    bool hasMBFFeatures() const { return m_compLevel >= mbf_compatibility; }
    bool isMBF21() const { return m_compLevel == mbf21_compatibility; }
    bool isHeretic() const { return m_gameType == GameType::Heretic; }
    bool isHexen() const { return m_gameType == GameType::Hexen; }
    bool isRaven() const { return isHeretic() || isHexen(); }
    bool comperr(size_t i) { return m_comperr[i] && allowIncompatibility(); }
    bool finaleShortcut() const;

    int boomLogicTic() const { return m_gameTic - m_boomBaseTic; }
    int trueLogicTic() const { return m_gameTic - m_trueBaseTic; }
    int getTerrainType(const std::string& flat) const;
    int getPlayerID(Player* player);
    int getSkillIdx() const { return m_skillInfoIdx; }

    // math
    Angle pointToAngleSlope(Fixed x1, Fixed y1, Fixed x, Fixed y, SlopeDivFn fn);
    Angle pointToAngle2(Fixed x1, Fixed y1, Fixed x, Fixed y);
    Angle pointToAngleEx(Fixed x, Fixed y);
    Angle pointToAngleEx2(Fixed x1, Fixed y1, Fixed x, Fixed y);

    Fixed getTimeFrac(double doomAccumulator);
    Fixed angleToSlope(int a);
    Fixed degToSlope(Fixed a);

private:
    bool isDoomnumAllowed(short type);
    Mobj* getSoundListener();

    struct AudioParams {
        float volume = 1;
        float pitch = 1;
        float pan = 0.5f;
    };

    AudioParams computeSpatialAudio(const Mobj* listener, const SoundOrigin* source, float baseVolume);
    void doCompleted();
    void doWorldDone();
    void updateSounds();
    void updateMusic();

public:
    PlayManager m_playManager{this};
    TicCmdBuilder m_ticCmdBuilder;
    CheatsManager m_cheatsManager{this};
    DemoManager m_demoManager{this};
    DehManager m_dehManager{this};
    MapInfoManager m_mapInfoManager{this};
    IntermissionScreen m_intermissionScreen{this};
    FinaleScreen m_finaleScreen{this};
    MessageManager m_messageManager{this};
    RewindManager m_rewindManager{this};
    std::unique_ptr<MapFormat> m_mapFormat = nullptr;
    std::vector<std::shared_ptr<Mobj>> m_mobjList;
    std::vector<Mobj*> m_brainTargets;

    std::vector<SpriteDef> m_spriteDefs;
    std::vector<MobjInfo> m_mobjInfo;
    std::vector<LumpTexture> m_switchList;
    int m_mobjTypeZero;
    std::vector<State> m_states;
    std::vector<std::string> m_spritenames;
    std::span<WeaponInfo> m_weaponInfo;
    std::vector<SkillInfo> m_skillInfos;
    std::vector<SfxInfo> m_sfx;
    std::vector<MusicInfo> m_music;
    std::vector<Episode> m_episodes;
    GameType m_gameType = GameType::Doom;
    std::array<Player, MAX_MAXPLAYERS> m_players;
    std::array<PlayerInfo, MAX_MAXPLAYERS> m_playerInfo;
    std::array<std::array<Thing, MAX_PLAYER_STARTS>, MAX_MAXPLAYERS> m_playerStarts;
    std::array<PlayerClass, NUMCLASSES> m_playerClasses;
    std::vector<PlayingSound> m_playingSounds;

    RNG m_rng;
    Map m_map;
    SkillInfo* m_skillInfo = nullptr;
    CompLevel m_compLevel = CompLevel::boom_202_compatibility;
    GameState m_gameState = GameState::GS_DEFAULT;
    MobjType m_mtPlayer = MT_NULL;
    MobjType m_mtBloodSplatter = MT_NULL;
    MobjType m_mtTfog = MT_NULL;
    MobjType m_mtBlood = MT_NULL;
    MobjType m_mtSkullPop = MT_NULL;
    DoorType m_doorNormal = DoorType::normal;
    DoorType m_doorOpen = DoorType::normal;
    DoorType m_doorRaiseIn5Mins = DoorType::normal;
    GameAction m_gameAction = ga_nothing;
    int m_gameTic = 0;
    int m_boomBaseTic = 0;
    int m_trueBaseTic = 0;
    unsigned int m_rngSeed = 1993;
    int m_demoInsurance = 0;
    int m_maxPlayers = 4;
    int m_totalLive = 0;
    int m_totalKills = 0;
    int m_totalItems = 0;
    int m_totalSecret = 0;
    int m_viewHeight = 41 * FRACUNIT;
    int m_consolePlayer = 0;
    int m_displayPlayer = 0;
    int m_initialHealth = 100;
    int m_initialBullets = 50;
    int m_maxHealth = 100;
    int m_maxHealthBonus = 200;
    int m_maxArmor = 200;
    int m_greenArmorClass = 1;
    int m_blueArmorClass = 2;
    int m_maxSoul = 200;
    int m_soulHealth = 100;
    int m_megaHealth = 200;
    int m_godHealth = 100;
    int m_idfaArmor = 200;
    int m_idfaArmorClass = 2;
    int m_idkfaArmor = 200;
    int m_idkfaArmorClass = 2;
    int m_bfgCells = 40;
    int m_monstersInfight = 0;
    int m_variableFriction = 1;
    int m_upmove = 0;
    int m_playerBobbing = 1;
    int m_newTorch = 0;
    int m_newTorchDelta = 0;
    int m_demoVer = 0;
    int m_distFriend = 128;
    int m_fuzzyAimShift = 0;
    int m_thrustFactor;
    int m_bloodSplatterShift;
    int m_bloodSplatterWeight;
    int m_jump;
    int m_telefogHeight = 0;
    int m_totalLevelTimes = 0;
    Fixed m_viewX = 0, m_viewY = 0, m_viewZ = 0;
    Angle m_viewAngle = 0, m_viewPitch = 0;
    WeaponType m_wpPistol;
    WeaponType m_wpFist;
    WeaponType m_wpChainsaw;
    Statenum m_nullState;
    SfxEnum m_sfxSawup;
    SfxEnum m_sfxTelept;
    SfxEnum m_sfxStnmov;
    SfxEnum m_sfxStnmovPlats;
    SfxEnum m_sfxSwtchn;
    SfxEnum m_sfxSwtchx;
    SfxEnum m_sfxDorcls;
    SfxEnum m_sfxDoropn;
    SfxEnum m_sfxDorlnd;
    SfxEnum m_sfxPstart;
    SfxEnum m_sfxPstop;
    SfxEnum m_sfxItemup;
    SfxEnum m_sfxPistol;
    SfxEnum m_sfxOof;
    SfxEnum m_sfxMenu;
    SfxEnum m_sfxSecret;
    SfxEnum m_sfxRevive;
    SfxEnum m_sfxConsole;
    bool m_netGame = false;
    int m_deathmatch = 0;
    bool m_nomonsters = false;
    bool m_demoRecording = false;
    bool m_demoPlayback = false;
    bool m_monsterInfighting = true;
    bool m_longTics = false;
    bool m_shortTics = false;
    bool m_movementSmooth = true;
    bool m_noInterpolateView = false;
    bool m_weaponRecoil = false;
    bool m_skipBlStart = false;
    bool m_allowPushers = false;
    bool m_monstersRemember = false;
    bool m_dogs = false;
    bool m_dogJumping = false;
    bool m_monsterBacking = false;
    bool m_monsterAvoidHazards = false;
    bool m_monsterFriction = false;
    bool m_helpFriends = false;
    bool m_monkeys = false;
    bool m_respawnParam = false;
    bool m_fastParam = false;
    bool m_wasFast = false;
    bool m_secretExit = false;
    bool m_pwadHelp2Check = false;
    bool m_automapActive = false;
    bool m_boomWeaponStateInjection = false;
    std::array<int, MBF_COMP_TOTAL> m_comp{};
    std::array<int, COMPERR_NUM> m_comperr{};
    std::array<int, NUMAMMO> m_maxAmmo = {200, 50, 300, 50, 0, 0};
    std::array<int, NUMAMMO> m_clipAmmo = {10, 4, 20, 1, 0, 0};

    std::span<Fixed> m_fineTangent;
    std::span<Fixed> m_fineSine;
    std::span<Angle> m_tanToAngle;
    Fixed* m_fineCosine = nullptr;

    int m_zmtMapspot = ZMT_UNDEFINED;
    int m_zmtMapspotGravity = ZMT_UNDEFINED;
    int m_zmtTeleportDest2 = ZMT_UNDEFINED;
    int m_zmtTeleportDest3 = ZMT_UNDEFINED;
    int m_zmtAmbientSound = ZMT_UNDEFINED;

    std::string m_playbackName = "";

    std::string m_skyFlatName;
    Camera m_walkCamera;
    TicVars m_ticVars;
    Input& m_input;
    ankerl::unordered_dense::set<Sector*> m_dirtyHeightSectors;
    ankerl::unordered_dense::set<Sector*> m_dirtyOtherSectors;
    glm::uvec2 m_dirtySidedefRange = NO_DIRTY_SIDEDEFS;
    MusicEnum m_musicPlaying = mus_None;
    std::string m_musicLumpPlaying{};
    MusInfo m_musInfo{};
    TicCmd* m_rewindCmd = nullptr;

    std::function<bool(int)> m_crossSubsectorFunc = nullptr;
    std::array<PrBoomComp, PC_MAX> m_prboomComp{
        PrBoomComp{0xffffffff, 0x02020615, 0, dsda_arg_force_monster_avoid_hazards},
        {0x00000000, 0x02040601, 0, dsda_arg_force_remove_slime_trails},
        {0x02020200, 0x02040801, 0, dsda_arg_force_no_dropoff},
        {0x00000000, 0x02040801, 0, dsda_arg_force_truncated_sector_specials},
        {0x00000000, 0x02040802, 0, dsda_arg_force_boom_brainawake},
        {0x00000000, 0x02040802, 0, dsda_arg_force_prboom_friction},
        {0x02020500, 0x02040000, 0, dsda_arg_reject_pad_with_ff},
        {0xffffffff, 0x02040802, 0, dsda_arg_force_lxdoom_demo_compatibility},
        {0x00000000, 0x0202061b, 0, dsda_arg_allow_ssg_direct},
        {0x00000000, 0x02040601, 0, dsda_arg_treat_no_clipping_things_as_not_blocking},
        {0x00000000, 0x02040803, 0, dsda_arg_force_incorrect_processing_of_respawn_frame_entry},
        {0x00000000, 0x02040601, 0, dsda_arg_force_correct_code_for_3_keys_doors_in_mbf},
        {0x00000000, 0x02040601, 0, dsda_arg_uninitialize_crush_field_for_stairs},
        {0x00000000, 0x02040802, 0, dsda_arg_force_boom_findnexthighestfloor},
        {0x00000000, 0x02040802, 0, dsda_arg_allow_sky_transfer_in_boom},
        {0x00000000, 0x02040803, 0, dsda_arg_apply_green_armor_class_to_armor_bonuses},
        {0x00000000, 0x02040803, 0, dsda_arg_apply_blue_armor_class_to_megasphere},
        {0x02020200, 0x02050003, 0, dsda_arg_force_incorrect_bobbing_in_boom},
        {0xffffffff, 0x00000000, 0, dsda_arg_boom_deh_parser},
        {0x00000000, 0x02050007, 0, dsda_arg_mbf_remove_thinker_in_killmobj},
        {0x00000000, 0x02050007, 0, dsda_arg_do_not_inherit_friendlyness_flag_on_spawn},
        {0x00000000, 0x02050007, 0, dsda_arg_do_not_use_misc12_frame_parameters_in_a_mushroom},
        {0x00000000, 0x02050102, 0, dsda_arg_apply_mbf_codepointers_to_any_complevel},
        {0x00000000, 0x02050104, 0, dsda_arg_reset_monsterspawner_params_after_loading},
    };

    LeaveData leave_data;

    struct Brain { /* killough 3/26/98: global state of boss brain */
        int easy = 0, targeton = 0;
    } m_brain;

    Mobj* m_missileMobj = nullptr;
    Fixed m_bulletSlope = 0;

private:
    std::unordered_map<std::string, int> m_terrainTypes;
    int m_skillInfoIdx = -1;
};

class DoomGame : public Game {
public:
    DoomGame(Input& input);
};

}