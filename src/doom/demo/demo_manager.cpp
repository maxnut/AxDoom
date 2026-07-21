#include "demo_manager.hpp"
#include "doom/defs.hpp"
#include "doom/game.hpp"
#include "doom/unchanged/m_swap.hpp"
#include "project_info.hpp"
#include "wad_manager.hpp"

namespace doom {

constexpr int RDH_SAFE = 0x00000001;
constexpr int RDH_SKIP_HEADER = 0x00000002;
constexpr int DEMOHEADER_RESPAWN = 0x20;
constexpr int DEMOHEADER_LONGTICS = 0x10;
constexpr int DEMOHEADER_NOMONSTERS = 0x02;
constexpr int MBF21_COMP_TOTAL = 25;
constexpr int MBF_GAME_OPTION_SIZE = 64;
constexpr int MBF21_GAME_OPTION_SIZE = (21 + MBF21_COMP_TOTAL);

size_t DemoManager::optionsSize() {
    return m_game->isMBF21() ? MBF21_GAME_OPTION_SIZE : MBF_GAME_OPTION_SIZE;
}

void DemoManager::loadDemo(const std::filesystem::path& path) {
    {
        std::ifstream file(path, std::ios::binary);
        m_playbackData = std::vector<uint8_t>(std::istreambuf_iterator<char>{file}, {});
    }

    m_playbackP = m_beginPlaybackP = loadDemoHeader(m_playbackData.data(), RDH_SAFE);
}

void DemoManager::restartPlayback() {
    m_playbackP = m_beginPlaybackP;
}

static int mbf21_comp_translation[MBF21_COMP_TOTAL] = {
    comp_telefrag,         comp_dropoff,   comp_vile,     comp_pain,       comp_skull,         comp_blazing,
    comp_doorlight,        comp_model,     comp_god,      comp_falloff,    comp_floors,        comp_skymap,
    comp_pursuit,          comp_doorstuck, comp_staylift, comp_zombie,     comp_stairs,        comp_infcheat,
    comp_zerotags,         comp_respawn,   comp_soul,     comp_ledgeblock, comp_friendlyspawn, comp_voodooscroller,
    comp_reservedlineflag,
};

const uint8_t* DemoManager::readOptions(const uint8_t* demoP) {
    const byte* target;

    if (m_game->isMBF21()) {
        return readOptions21(demoP);
    }

    target = demoP + optionsSize();

    m_game->m_monstersRemember = *demoP++;

    m_game->m_variableFriction = *demoP; // ice & mud
    demoP++;

    m_game->m_weaponRecoil = *demoP; // weapon recoil
    demoP++;

    m_game->m_allowPushers = *demoP; // MT_PUSH Things
    demoP++;

    demoP++;

    m_game->m_playerBobbing = *demoP; // whether player bobs or not
    demoP++;

    // killough 3/6/98: add parameters to savegame, move from demo
    m_game->m_respawnParam = *demoP++;
    m_game->m_fastParam = *demoP++;
    m_game->m_nomonsters = *demoP++;

    m_game->m_demoInsurance = *demoP++; // killough 3/31/98

    // killough 3/26/98: Added rngseed to demos; 3/31/98: moved here

    m_game->m_rngSeed = *demoP++ & 0xff;
    m_game->m_rngSeed <<= 8;
    m_game->m_rngSeed += *demoP++ & 0xff;
    m_game->m_rngSeed <<= 8;
    m_game->m_rngSeed += *demoP++ & 0xff;
    m_game->m_rngSeed <<= 8;
    m_game->m_rngSeed += *demoP++ & 0xff;

    // Options new to v2.03
    if (m_game->hasMBFFeatures()) {
        m_game->m_monsterInfighting = *demoP++; // killough 7/19/98

        m_game->m_dogs = *demoP++; // killough 7/19/98

        demoP += 2;

        m_game->m_distFriend = *demoP++ << 8; // killough 8/8/98
        m_game->m_distFriend += *demoP++;

        m_game->m_monsterBacking = *demoP++; // killough 9/8/98

        m_game->m_monsterAvoidHazards = *demoP++; // killough 9/9/98

        m_game->m_monsterFriction = *demoP++; // killough 10/98

        m_game->m_helpFriends = *demoP++; // killough 9/9/98

        m_game->m_dogJumping = *demoP++; // killough 10/98

        m_game->m_monkeys = *demoP++;

        { // killough 10/98: a compatibility vector now
            for (size_t i = 0; i < MBF_COMP_TOTAL; i++) m_game->m_comp[i] = *demoP++;
        }

        // unused forceOldBsp
        demoP++;
    } else /* defaults for versions <= 2.02 */
    {
        /* G_Compatibility will set these */
    }

    m_game->compatibility();

    return target;
}

const uint8_t* DemoManager::readOptions21(const uint8_t* demoP) {
    // not configurable in mbf21
    m_game->m_variableFriction = 1;
    m_game->m_allowPushers = 1;
    m_game->m_demoInsurance = 0;

    m_game->m_monstersRemember = *demoP++;
    m_game->m_weaponRecoil = *demoP++;
    m_game->m_playerBobbing = *demoP++;

    /*m_game->respawnparm = **/ demoP++;
    /*m_game->fastparm = **/ demoP++;
    m_game->m_nomonsters = *demoP++;

    m_game->m_rngSeed = *demoP++ & 0xff;
    m_game->m_rngSeed <<= 8;
    m_game->m_rngSeed += *demoP++ & 0xff;
    m_game->m_rngSeed <<= 8;
    m_game->m_rngSeed += *demoP++ & 0xff;
    m_game->m_rngSeed <<= 8;
    m_game->m_rngSeed += *demoP++ & 0xff;

    m_game->m_monsterInfighting = *demoP++;
    m_game->m_dogs = *demoP++;

    m_game->m_distFriend = *demoP++ << 8;
    m_game->m_distFriend += *demoP++;

    m_game->m_monsterBacking = *demoP++;
    m_game->m_monsterAvoidHazards = *demoP++;
    m_game->m_monsterFriction = *demoP++;
    m_game->m_helpFriends = *demoP++;
    m_game->m_dogJumping = *demoP++;
    m_game->m_monkeys = *demoP++;

    int count = *demoP++;

    if (count > MBF21_COMP_TOTAL) throw std::runtime_error("Encountered unknown mbf21 compatibility options!");

    for (size_t i = 0; i < count; i++) m_game->m_comp[mbf21_comp_translation[i]] = *demoP++;

    // comp_voodooscroller
    if (count < 24) m_game->m_comp[mbf21_comp_translation[23]] = 1;

    // comp_reservedlineflag
    if (count < 25) m_game->m_comp[mbf21_comp_translation[24]] = 0;

    m_game->compatibility();

    return demoP;
}

const uint8_t* DemoManager::loadDemoHeader(const uint8_t* demoP, unsigned int params) {
    const uint8_t* headerP = demoP;

    m_demoVersion = *demoP++;
    m_game->m_longTics = false;

    if (m_demoVersion == 255) {
        throw std::runtime_error("TODO");
    }

    // e6y
    // Handling of unrecognized demo formats
    // Versions up to 1.2 use a 7-byte header - first byte is a skill level.
    // Versions after 1.2 use a 13-byte header - first byte is a demoversion.
    // BOOM's demoversion starts from 200
    if (!((m_demoVersion >= 0 && m_demoVersion <= 4) || (m_demoVersion >= 104 && m_demoVersion <= 111) ||
          (m_demoVersion >= 200 && m_demoVersion <= 214) || (m_demoVersion == 221))) {
        throw std::runtime_error("Unknown demo format: " + std::to_string(m_demoVersion));
    }

    if (m_demoVersion < 200) // Autodetect old demos
    {
        if (m_demoVersion >= 111) m_game->m_longTics = 1;

        // killough 3/2/98: force these variables to be 0 in demo_compatibility

        m_game->m_variableFriction = 0;

        m_game->m_weaponRecoil = 0;

        m_game->m_allowPushers = 0;

        m_game->m_monsterInfighting = 1; // killough 7/19/98

        m_game->m_dogs = 0; // killough 7/19/98
        m_game->m_dogJumping = 0; // killough 10/98

        m_game->m_monsterBacking = 0; // killough 9/8/98

        m_game->m_monsterAvoidHazards = 0; // killough 9/9/98

        m_game->m_monsterFriction = 0; // killough 10/98
        m_game->m_helpFriends = 0; // killough 9/9/98
        m_game->m_monkeys = 0;

        // killough 3/6/98: rearrange to fix savegame bugs (moved fastparm,
        // respawnparm, nomonsters flags to G_LoadOptions()/G_SaveOptions())

        if ((m_skill = m_demoVersion) >= 100) // For demos from versions >= 1.4
        {
            //e6y: check for overrun
            // if (CheckForOverrun(header_p, demoP, size, 8, failonerror))
            //     return NULL;

            m_game->m_compLevel = getOriginalDoomCompatLevel();
            m_skill = *demoP++;
            m_episode = *demoP++;
            m_map = *demoP++;
            m_game->m_deathmatch = *demoP++;
            m_game->m_respawnParam = *demoP++;
            m_game->m_fastParam = *demoP++;
            m_game->m_nomonsters = *demoP++;
            m_game->m_consolePlayer = *demoP++;
        } else {
            //e6y: check for overrun
            // if (CheckForOverrun(header_p, demoP, size, 2, failonerror))
            //     return NULL;

            m_game->m_compLevel = doom_12_compatibility;
            m_episode = *demoP++;
            m_map = *demoP++;
            m_game->m_deathmatch = m_game->m_respawnParam = m_game->m_fastParam = m_game->m_nomonsters =
                m_game->m_consolePlayer = 0;

            // e6y
            // Ability to force -nomonsters and -respawn for playback of 1.2 demos.
            // Demos recorded with Doom.exe 1.2 did not contain any information
            // about whether these parameters had been used. In order to play them
            // back, you should add them to the command-line for playback.
            // There is no more desynch on mesh.lmp @ mesh.wad
            // prboom -iwad doom.wad -file mesh.wad -playdemo mesh.lmp -nomonsters
            // http://www.doomworld.com/idgames/index.php?id=13976
            // respawnparm = dsda_Flag(dsda_arg_respawn);
            // fastparm = dsda_Flag(dsda_arg_fast);
            // nomonsters = dsda_Flag(dsda_arg_nomonsters);

            constexpr int DEMOHEADER_RESPAWN = 0x20;
            constexpr int DEMOHEADER_LONGTICS = 0x10;
            constexpr int DEMOHEADER_NOMONSTERS = 0x02;

            // Read special parameter bits from player one byte.
            // This aligns with vvHeretic demo usage:
            //   0x20 = -respawn
            //   0x10 = -longtics
            //   0x02 = -nomonsters
            if (m_game->isRaven()) {
                // if (current & DEMOHEADER_RESPAWN) respawnparm = true;
                if (*demoP & DEMOHEADER_LONGTICS /* || dsda_Flag(dsda_arg_longtics)*/) m_game->m_longTics = true;
                if (*demoP & DEMOHEADER_NOMONSTERS) m_game->m_nomonsters = true;
            }
        }
        m_game->compatibility();
    } else // new versions of demos
    {
        demoP += 6;
        switch (m_demoVersion) {
        case 200: /* BOOM */
        case 201:
            //e6y: check for overrun
            // if (CheckForOverrun(header_p, demoP, size, 1, failonerror))
            //     return NULL;

            if (!*demoP++)
                m_game->m_compLevel = boom_201_compatibility;
            else
                m_game->m_compLevel = boom_compatibility_compatibility;
            break;
        case 202:
            //e6y: check for overrun
            // if (CheckForOverrun(header_p, demoP, size, 1, failonerror))
            // return NULL;

            if (!*demoP++)
                m_game->m_compLevel = boom_202_compatibility;
            else
                m_game->m_compLevel = boom_compatibility_compatibility;
            break;
        case 203:
            /* LxDoom or MBF - determine from signature
         * cph - load compatibility level */
            switch (*(headerP + 2)) {
            case 'B': /* LxDoom */
                /* cph - DEMOSYNC - LxDoom demos recorded in compatibility modes support dropped */
                m_game->m_compLevel = lxdoom_1_compatibility;
                break;
            case 'M':
                m_game->m_compLevel = mbf_compatibility;
                demoP++;
                break;
            }
            break;
        case 210:
            m_game->m_compLevel = prboom_2_compatibility;
            demoP++;
            break;
        case 211:
            m_game->m_compLevel = prboom_3_compatibility;
            demoP++;
            break;
        case 212:
            m_game->m_compLevel = prboom_4_compatibility;
            demoP++;
            break;
        case 213:
            m_game->m_compLevel = prboom_5_compatibility;
            demoP++;
            break;
        case 214:
            m_game->m_compLevel = prboom_6_compatibility;
            m_game->m_longTics = 1;
            demoP++;
            break;
        case 221:
            m_game->m_compLevel = mbf21_compatibility;
            m_game->m_longTics = 1;
            break;
        }
        //e6y: check for overrun
        // if (CheckForOverrun(header_p, demoP, size, 5, failonerror))
        //     return NULL;

        m_skill = *demoP++;
        m_episode = *demoP++;
        m_map = *demoP++;
        m_game->m_deathmatch = *demoP++;
        m_game->m_consolePlayer = *demoP++;

        //e6y: check for overrun
        // if (CheckForOverrun(header_p, demoP, size, dsda_GameOptionSize(), failonerror))
        //     return NULL;

        demoP = readOptions(demoP); // killough 3/1/98: Read game options

        if (m_demoVersion == 200) // killough 6/3/98: partially fix v2.00 demos
            demoP += 256 - optionsSize();
    }

    // if (sizeof(comp_lev_str) / sizeof(comp_lev_str[0]) != MAX_COMPATIBILITY_LEVEL)
    //     I_Error("G_ReadDemoHeader: compatibility level strings incomplete");

    for (size_t i = 0; i < m_game->m_maxPlayers; i++) m_game->m_playerInfo[i].m_inGame = false;

    if (m_game->hasDemoCompatibility() || m_demoVersion < 200) //e6y  // only 4 players can exist in old demos
    {
        if (m_game->isHexen()) {
            //e6y: check for overrun
            // if (CheckForOverrun(header_p, demo_p, size, g_maxplayers, failonerror))
            //     return NULL;

            for (size_t i = 0; i < m_game->m_maxPlayers; i++) {
                auto& info = m_game->m_playerInfo[i];
                info.m_inGame = (*demoP++) != 0;
                info.m_class = PlayerClassType(*demoP++ + 1);
            }
        } else {
            //e6y: check for overrun
            // if (CheckForOverrun(header_p, demoP, size, g_maxplayers, failonerror))
            //     return NULL;

            for (size_t i = 0; i < m_game->m_maxPlayers; i++) m_game->m_playerInfo[i].m_inGame = *demoP++;
        }
    } else {
        //e6y: check for overrun
        // if (CheckForOverrun(header_p, demoP, size, g_maxplayers, failonerror))
        //     return NULL;

        for (size_t i = 0; i < m_game->m_maxPlayers; i++) m_game->m_playerInfo[i].m_inGame = *demoP++;
        demoP += FUTURE_MAXPLAYERS - m_game->m_maxPlayers;
    }

    // {
    //     dsda_arg_t* arg;

    //     arg = dsda_Arg(dsda_arg_consoleplayer);
    //     if (arg->found) {
    //         consoleplayer = arg->value.v_int;

    //         if (consoleplayer >= g_maxplayers || !playeringame[consoleplayer])
    //             consoleplayer = 0;
    //     }
    // }

    m_game->m_displayPlayer = m_game->m_consolePlayer;

    if (m_game->m_playerInfo[1].m_inGame) {
        m_game->m_netGame = true;
    }

    if (!(params & RDH_SKIP_HEADER)) {
        // G_InitNew(skill, episode, map, true);
        // TODO
        // demoP = dsda_EvaluateDemoStartPoint(demoP);
    }

    // for (size_t i = 0; i < m_game->m_maxPlayers; i++) // killough 4/24/98
    //     m_game->m_playerInfo[i].m_player->cheats = 0;

    m_bytesPerTic = m_game->m_longTics ? 5 : 4;
    if (m_game->isRaven()) m_bytesPerTic += 2;
    if (m_exCmdEnabled) m_bytesPerTic += 1;

    // e6y
    // additional params
    // {
    //     const byte* p = demoP;

    //     dsda_EvaluateBytesPerTic();

    //     demoPlayerscount = 0;
    //     demo_tics_count = 0;
    //     strcpy(demo_len_st, "-");

    //     for (i = 0; i < g_maxplayers; i++) {
    //         if (playeringame[i]) {
    //             demoPlayerscount++;
    //         }
    //     }

    //     if (demoPlayerscount > 0 && demolength > 0) {
    //         demo_tics_count = dsda_DemoTicsCount(p, demobuffer, demolength);

    //         snprintf(demo_len_st,
    //                  sizeof(demo_len_st),
    //                  "\x1b\x35/%d:%02d",
    //                  demo_tics_count / TICRATE / 60,
    //                  (demo_tics_count % (60 * TICRATE)) / TICRATE);
    //     }
    // }

    return demoP;
}

CompLevel DemoManager::getOriginalDoomCompatLevel() {
    int level;

    // level = dsda_CompatibilityLevel();
    // if (level >= 0)
    //     return level;

    if (m_demoVersion == 110) return tasdoom_compatibility;
    if (m_demoVersion < 107) return doom_1666_compatibility;
    if (WadManager::get()->getGameMode() == retail) return ultdoom_compatibility;
    if (WadManager::get()->getMission() == Mission::pack_tnt || WadManager::get()->getMission() == Mission::pack_plut)
        return finaldoom_compatibility;
    return doom2_19_compatibility;
}

void DemoManager::tryPlaybackOneTick(TicCmd& cmd) {
    if (*m_playbackP == 0x80) {
        return;
    }
    playbackOneTick(cmd, &m_playbackP);
}

void DemoManager::playbackOneTick(TicCmd& cmd, const uint8_t** dataP) {
    unsigned char at = 0; // e6y: for tasdoom demo format

    // static int ncall = 0;
    // struct DemoData {
    //     bool operator!=(const DemoData& o) const {
    //         return x!=o.x||y!=o.y||z!=o.z||mx!=o.mx||my!=o.my||mz!=o.mz||a!=o.a;
    //     }
    //     int x,y,z,mx,my,mz,a;
    // };

    // static std::vector<DemoData> booms;
    // if (booms.empty()) {
    //     std::ifstream file("diocan.bin", std::ios::binary);
    //     file.seekg(0, std::ios::end);
    //     std::size_t size = file.tellg();
    //     file.seekg(0, std::ios::beg);
    //     booms.resize(size / sizeof(DemoData));
    //     file.read(reinterpret_cast<char*>(booms.data()), size);
    // }

    // if (ncall++ < booms.size()) {
    //     DemoData expected = booms[ncall - 1];
    //     Player* p = m_game->m_playerInfo[m_game->m_consolePlayer].m_player;
    //     DemoData got;
    //     if(p) got = {p->x,p->y,p->z,p->momx,p->momy,p->momz,(int)p->angle.m_value};
    //     else got = {INT_MIN,INT_MIN,INT_MIN,INT_MIN,INT_MIN,INT_MIN,INT_MIN};
    //     if (got != expected) {
    //         spdlog::error("rng desync {}", ncall);
    //     }
    // }
    // else if(ncall >= booms.size()) {
    //     spdlog::debug("done0");
    // }

    cmd.forwardmove = (signed char)(*(*dataP)++);
    cmd.sidemove = (signed char)(*(*dataP)++);
    if (!m_game->m_longTics) {
        cmd.angleturn = ((unsigned char)(at = *(*dataP)++)) << 8;
    } else {
        unsigned int lowbyte = (unsigned char)(*(*dataP)++);
        cmd.angleturn = (((signed int)(*(*dataP)++)) << 8) + lowbyte;
    }
    cmd.buttons = (unsigned char)(*(*dataP)++);

    if (m_game->isRaven()) {
        cmd.lookfly = (unsigned char)(*(*dataP)++);
        cmd.arti = (unsigned char)(*(*dataP)++);
    }

    // e6y: ability to play tasdoom demos directly
    if (m_game->m_compLevel == tasdoom_compatibility) {
        signed char tmp = cmd.forwardmove;
        cmd.forwardmove = cmd.sidemove;
        cmd.sidemove = (signed char)at;
        cmd.angleturn = ((unsigned char)cmd.buttons) << 8;
        cmd.buttons = (byte)tmp;
    }

    readExCmd(cmd, dataP);
}

void DemoManager::readExCmd(TicCmd& cmd, const uint8_t** dataP) {
    const byte* demo_p = *dataP;

    if (!m_exCmdEnabled) return;

    cmd.ex.actions = *demo_p++;
    if (cmd.ex.actions & XC_SAVE) cmd.ex.save_slot = *demo_p++;
    if (cmd.ex.actions & XC_LOAD) cmd.ex.load_slot = *demo_p++;

    if (cmd.ex.actions & XC_LOOK) {
        signed short lowbyte = *demo_p++;
        cmd.ex.look = ((signed short)(*demo_p++) << 8) + lowbyte;
    } else
        cmd.ex.look = 0;

    *dataP = demo_p;
}

void DemoManager::beginRecording() {
    std::vector<uint8_t> demostart(1000);
    uint8_t* ptr = demostart.data();
    m_game->m_longTics = false;

    /* cph - 3 demo record formats supported: MBF+, BOOM, and Doom v1.9 */
    if (m_game->hasMBFFeatures()) {
        { /* Write version code into demo */
            unsigned char v = 0;
            switch (m_game->m_compLevel) {
            case mbf_compatibility:
                v = 203;
                break; // e6y: Bug in MBF compatibility mode fixed
            case prboom_2_compatibility:
                v = 210;
                break;
            case prboom_3_compatibility:
                v = 211;
                break;
            case prboom_4_compatibility:
                v = 212;
                break;
            case prboom_5_compatibility:
                v = 213;
                break;
            case prboom_6_compatibility:
                v = 214;
                m_game->m_longTics = true;
                break;
            case mbf21_compatibility:
                v = 221;
                m_game->m_longTics = true;
                // m_game->m_shortTics = !dsda_Flag(dsda_arg_longtics);
                m_game->m_shortTics = true;
                break;
            default:
                throw std::runtime_error("PrBoom compatibility level unrecognised?");
            }
            *ptr++ = v;
        }

        // signature
        *ptr++ = 0x1d;
        *ptr++ = 'M';
        *ptr++ = 'B';
        *ptr++ = 'F';
        *ptr++ = 0xe6;
        *ptr++ = '\0';

        if (!m_game->isMBF21()) {
            // boom compatibility mode flag, which has no meaning in mbf+
            *ptr++ = 0;
        }

        *ptr++ = m_game->m_skillInfo - m_game->m_skillInfos.data();
        *ptr++ = m_game->m_map.m_episode;
        *ptr++ = m_game->m_map.m_mapNum;
        *ptr++ = m_game->m_deathmatch;
        *ptr++ = m_game->m_consolePlayer;

        ptr = writeOptions(ptr); // killough 3/1/98: Save game options

        for (size_t i = 0; i < m_game->m_maxPlayers; i++) *ptr++ = m_game->m_playerInfo[i].m_inGame;

        // killough 2/28/98:
        // We always store at least FUTURE_MAXPLAYERS bytes in demo, to
        // support enhancements later w/o losing demo compatibility

        for (size_t i = m_game->m_maxPlayers; i < FUTURE_MAXPLAYERS; i++) *ptr++ = 0;

    } else if (m_game->m_compLevel > boom_compatibility_compatibility) {
        byte v = 0, c = 0; /* Nominally, version and compatibility bits */
        switch (m_game->m_compLevel) {
        case boom_compatibility_compatibility:
            v = 202, c = 1;
            break;
        case boom_201_compatibility:
            v = 201;
            c = 0;
            break;
        case boom_202_compatibility:
            v = 202, c = 0;
            break;
        default:
            throw std::runtime_error("Boom compatibility level unrecognised?");
        }
        *ptr++ = v;

        // signature
        *ptr++ = 0x1d;
        *ptr++ = 'B';
        *ptr++ = 'o';
        *ptr++ = 'o';
        *ptr++ = 'm';
        *ptr++ = 0xe6;

        /* CPhipps - save compatibility level in demos */
        *ptr++ = c;

        *ptr++ = m_game->m_skillInfo - m_game->m_skillInfos.data();
        *ptr++ = m_game->m_map.m_episode;
        *ptr++ = m_game->m_map.m_mapNum;
        *ptr++ = m_game->m_deathmatch;
        *ptr++ = m_game->m_consolePlayer;

        ptr = writeOptions(ptr); // killough 3/1/98: Save game options

        for (size_t i = 0; i < m_game->m_maxPlayers; i++) *ptr++ = m_game->m_playerInfo[i].m_inGame;

        // killough 2/28/98:
        // We always store at least FUTURE_MAXPLAYERS bytes in demo, to
        // support enhancements later w/o losing demo compatibility

        for (size_t i = m_game->m_maxPlayers; i < FUTURE_MAXPLAYERS; i++) *ptr++ = 0;
    } else if (!m_game->isRaven()) { // cph - write old v1.9 demos (might even sync)
        unsigned char v = 109;
        // longtics = dsda_Flag(dsda_arg_longtics);
        m_game->m_longTics = false;
        if (m_game->m_longTics) {
            v = 111;
        } else {
            switch (m_game->m_compLevel) {
            case doom_1666_compatibility:
                v = 106;
                break;
            case tasdoom_compatibility:
                v = 110;
                break;
            default:
                break;
            }
        }
        *ptr++ = v;
        *ptr++ = m_game->m_skillInfo - m_game->m_skillInfos.data();
        *ptr++ = m_game->m_map.m_episode;
        *ptr++ = m_game->m_map.m_mapNum;
        *ptr++ = m_game->m_deathmatch;
        *ptr++ = m_game->m_respawnParam;
        *ptr++ = m_game->m_fastParam;
        *ptr++ = m_game->m_nomonsters;
        *ptr++ = m_game->m_consolePlayer;
        for (size_t i = 0; i < 4; i++) // intentionally hard-coded 4 -- killough
            *ptr++ = m_game->m_playerInfo[i].m_inGame;
    } else { // versionless raven
        *ptr++ = m_game->m_skillInfo - m_game->m_skillInfos.data();
        *ptr++ = m_game->m_map.m_episode;
        *ptr++ = m_game->m_map.m_mapNum;

        // Write special parameter bits onto player one byte.
        // This aligns with vvHeretic demo usage:
        //   0x20 = -respawn
        //   0x10 = -longtics
        //   0x02 = -nomonsters
        *ptr = 1; // assume player one exists
        if (m_game->m_respawnParam) *ptr |= DEMOHEADER_RESPAWN;
        if (m_game->m_longTics) *ptr |= DEMOHEADER_LONGTICS;
        if (m_game->m_nomonsters) *ptr |= DEMOHEADER_NOMONSTERS;
        ptr++;

        if (m_game->isHeretic()) {
            for (size_t i = 1; i < m_game->m_maxPlayers; i++) *ptr++ = m_game->m_playerInfo[i].m_inGame;
        } else {
            *ptr++ = m_game->m_playerInfo[0].m_class - 1;
            for (size_t i = 1; i < m_game->m_maxPlayers; i++) {
                *ptr++ = m_game->m_playerInfo[i].m_inGame;
                *ptr++ = m_game->m_playerInfo[i].m_class - 1;
            }
        }
    }

    m_bytesPerTic = m_game->m_longTics ? 5 : 4;
    if (m_game->isRaven()) m_bytesPerTic += 2;
    if (m_exCmdEnabled) m_bytesPerTic += 1;

    writeToDemo({demostart.data(), size_t(ptr - demostart.data())});
}

void DemoManager::writeToDemo(std::span<uint8_t> data) {
    m_recordData.insert(m_recordData.end(), data.begin(), data.end());
}

uint8_t* DemoManager::writeOptions21(uint8_t* demoP) {
    byte* target = demoP + optionsSize();

    *demoP++ = m_game->m_monstersRemember;
    *demoP++ = m_game->m_weaponRecoil;
    *demoP++ = m_game->m_playerBobbing;

    *demoP++ = m_game->m_respawnParam;
    *demoP++ = m_game->m_fastParam;
    *demoP++ = m_game->m_nomonsters;

    *demoP++ = (byte)((m_game->m_rngSeed >> 24) & 0xff);
    *demoP++ = (byte)((m_game->m_rngSeed >> 16) & 0xff);
    *demoP++ = (byte)((m_game->m_rngSeed >> 8) & 0xff);
    *demoP++ = (byte)(m_game->m_rngSeed & 0xff);

    *demoP++ = m_game->m_monsterInfighting;
    *demoP++ = m_game->m_dogs;

    *demoP++ = (m_game->m_distFriend >> 8) & 0xff;
    *demoP++ = m_game->m_distFriend & 0xff;

    *demoP++ = m_game->m_monsterBacking;
    *demoP++ = m_game->m_monsterAvoidHazards;
    *demoP++ = m_game->m_monsterFriction;
    *demoP++ = m_game->m_helpFriends;
    *demoP++ = m_game->m_dogJumping;
    *demoP++ = m_game->m_monkeys;

    *demoP++ = MBF21_COMP_TOTAL;
    for (size_t i = 0; i < MBF21_COMP_TOTAL; i++) *demoP++ = m_game->m_comp[mbf21_comp_translation[i]] != 0;

    if (demoP != target) throw std::runtime_error("dsda_GameOptionSize is too small");

    return demoP;
}

uint8_t* DemoManager::writeOptions(uint8_t* demoP) {
    byte* target;

    if (m_game->isMBF21()) {
        return writeOptions21(demoP);
    }

    target = demoP + optionsSize();

    *demoP++ = m_game->m_monstersRemember; // part of monster AI

    *demoP++ = m_game->m_variableFriction; // ice & mud

    *demoP++ = m_game->m_weaponRecoil; // weapon recoil

    *demoP++ = m_game->m_allowPushers; // MT_PUSH Things

    *demoP++ = 0;

    *demoP++ = m_game->m_playerBobbing; // whether player bobs or not

    // killough 3/6/98: add parameters to savegame, move around some in demos
    *demoP++ = m_game->m_respawnParam;
    *demoP++ = m_game->m_fastParam;
    *demoP++ = m_game->m_nomonsters;

    *demoP++ = m_game->m_demoInsurance; // killough 3/31/98

    // killough 3/26/98: Added rngseed. 3/31/98: moved here
    *demoP++ = (byte)((m_game->m_rngSeed >> 24) & 0xff);
    *demoP++ = (byte)((m_game->m_rngSeed >> 16) & 0xff);
    *demoP++ = (byte)((m_game->m_rngSeed >> 8) & 0xff);
    *demoP++ = (byte)(m_game->m_rngSeed & 0xff);

    // Options new to v2.03 begin here

    *demoP++ = m_game->m_monsterInfighting; // killough 7/19/98

    *demoP++ = m_game->m_dogs; // killough 7/19/98

    *demoP++ = 0;
    *demoP++ = 0;

    *demoP++ = (m_game->m_distFriend >> 8) & 0xff; // killough 8/8/98
    *demoP++ = m_game->m_distFriend & 0xff; // killough 8/8/98

    *demoP++ = m_game->m_monsterBacking; // killough 9/8/98

    *demoP++ = m_game->m_monsterAvoidHazards; // killough 9/9/98

    *demoP++ = m_game->m_monsterFriction; // killough 10/98

    *demoP++ = m_game->m_helpFriends; // killough 9/9/98

    *demoP++ = m_game->m_dogJumping;

    *demoP++ = m_game->m_monkeys;

    { // killough 10/98: a compatibility vector now
        int i;
        for (i = 0; i < MBF_COMP_TOTAL; i++) *demoP++ = m_game->m_comp[i] != 0;
    }

    // unused forceOldBsp
    *demoP++ = 0;

    //----------------
    // Padding at end
    //----------------
    while (demoP < target) *demoP++ = 0;

    if (demoP != target) throw std::runtime_error("optionsSize is too small");

    return target;
}

void DemoManager::writeTicCmd(TicCmd& cmd) {
    std::array<uint8_t, 10> buf;
    uint8_t* p = buf.data();

    if (m_game->m_compLevel == tasdoom_compatibility) {
        *p++ = cmd.buttons;
        *p++ = cmd.forwardmove;
        *p++ = cmd.sidemove;
        *p++ = (cmd.angleturn + 128) >> 8;
    } else {
        *p++ = cmd.forwardmove;
        *p++ = cmd.sidemove;
        if (!m_game->m_longTics) {
            *p++ = (cmd.angleturn + 128) >> 8;
        } else {
            signed short a = cmd.angleturn;
            *p++ = a & 0xff;
            *p++ = (a >> 8) & 0xff;
        }
        *p++ = cmd.buttons;

        if (m_game->isRaven()) {
            *p++ = cmd.lookfly;
            *p++ = cmd.arti;
        }
    }

    writeExCmd(&p, cmd);

    writeToDemo({buf.data(), size_t(p - buf.data())});
    m_demoTics++;

    // G_ReadOneTick(cmd, &data_p);
}

void DemoManager::writeExCmd(uint8_t** demoP, TicCmd& cmd) {
    uint8_t* demo_p = *demoP;

    if (!m_exCmdEnabled) return;

    *demo_p++ = cmd.ex.actions;
    if (cmd.ex.actions & XC_SAVE) *demo_p++ = cmd.ex.save_slot;
    if (cmd.ex.actions & XC_LOAD) *demo_p++ = cmd.ex.load_slot;

    if (cmd.ex.actions & XC_LOOK) {
        *demo_p++ = cmd.ex.look & 0xff;
        *demo_p++ = (cmd.ex.look >> 8) & 0xff;
    }

    *demoP = demo_p;
}

int DemoManager::endRecording(const std::filesystem::path& path) {
    int endMarkerLocation = m_recordData.size();
    byte end_marker = 0x80;
    writeToDemo({&end_marker, 1});

    // dsda_WriteExtraDemoHeaderData(end_marker_location);
    writeFooter();

    std::ofstream of(path, std::ios::binary);
    of.write((char*)m_recordData.data(), m_recordData.size());

    return endMarkerLocation;
}

const uint8_t* DemoManager::demoMarkerPosition(std::span<uint8_t> data, GameType type) {
    int bpt;
    const uint8_t* p = skipDemoHeader(data.data(), bpt, type);

    while (p < data.data() + data.size() && *p != 0x80) {
        p += bpt;
    }

    if (*p != 0x80) return nullptr;

    return p;
}

std::vector<uint8_t> DemoManager::getExDemoFooter(const std::filesystem::path& path, GameType type) {
    std::ifstream file(path, std::ios::binary);
    auto data = std::vector<uint8_t>(std::istreambuf_iterator<char>{file}, {});
    const uint8_t* p = demoMarkerPosition(data, type);

    std::vector<uint8_t> ret;

    if (p) {
        //skip DEMOMARKER
        p++;

        int64_t res = p - data.data();
        //seach for the "PWAD" signature after ENDDEMOMARKER
        while (res + sizeof(WadInfo) < data.size()) {
            if (!memcmp(p, "PWAD", 4)) {
                size_t off = p - data.data();
                ret.insert(ret.begin(), data.begin() + off, data.end());
                break;
            }
            p++;
        }
    }

    return ret;
}

const uint8_t* DemoManager::skipDemoHeader(const uint8_t* demoP, int& bpt, GameType type) {
    const uint8_t* headerP = demoP;

    int demoVersion = *demoP++;
    bool mbf21 = false;
    bool longTics = false;

    if (demoVersion == 255) {
        throw std::runtime_error("TODO");
    }

    // e6y
    // Handling of unrecognized demo formats
    // Versions up to 1.2 use a 7-byte header - first byte is a skill level.
    // Versions after 1.2 use a 13-byte header - first byte is a demoversion.
    // BOOM's demoversion starts from 200
    if (!((demoVersion >= 0 && demoVersion <= 4) || (demoVersion >= 104 && demoVersion <= 111) ||
          (demoVersion >= 200 && demoVersion <= 214) || (demoVersion == 221))) {
        throw std::runtime_error("Unknown demo format: " + std::to_string(demoVersion));
    }

    if (demoVersion < 200) // Autodetect old demos
    {
        if (demoVersion >= 111) longTics = true;

        if (demoVersion >= 100) // For demos from versions >= 1.4
        {
            demoP += 8;
        } else {
            demoP += 2;
            constexpr int DEMOHEADER_LONGTICS = 0x10;

            if (type == GameType::Heretic || type == GameType::Hexen) {
                // if (current & DEMOHEADER_RESPAWN) respawnparm = true;
                if (*demoP & DEMOHEADER_LONGTICS /* || dsda_Flag(dsda_arg_longtics)*/) longTics = true;
            }
        }
    } else // new versions of demos
    {
        demoP += 6;
        switch (demoVersion) {
        case 200: /* BOOM */
        case 201:
        case 202:
        case 210:
        case 211:
        case 212:
        case 213:
            demoP++;
            break;
        case 203:
            /* LxDoom or MBF - determine from signature
         * cph - load compatibility level */
            switch (*(headerP + 2)) {
            case 'B': /* LxDoom */
                break;
            case 'M':
                demoP++;
                break;
            }
            break;
        case 214:
            demoP++;
            longTics = true;
            break;
        case 221:
            mbf21 = true;
            longTics = true;
            break;
        }
        demoP += 5;

        size_t optSize = mbf21 ? MBF21_GAME_OPTION_SIZE : MBF_GAME_OPTION_SIZE;
        demoP += optSize;

        if (demoVersion == 200) // killough 6/3/98: partially fix v2.00 demos
            demoP += 256 - optSize;
    }

    if (demoVersion < 200) //e6y  // only 4 players can exist in old demos
    {
        if (type == GameType::Hexen) {
            demoP += 16;
        } else {
            demoP += 4;
        }
    } else {
        demoP += 4;
        demoP += FUTURE_MAXPLAYERS - 4;
    }

    bpt = longTics ? 5 : 4;
    if (type == GameType::Heretic || type == GameType::Hexen) bpt += 2;
    // if (m_exCmdEnabled) bpt += 1;

    return demoP;
}

WadInfo* DemoManager::readPWADTable(std::span<uint8_t> data) {
    if (!data.empty() && data.size() > sizeof(WadInfo)) {
        WadInfo* header = (WadInfo*)data.data();
        if (strncmp(header->identification, "IWAD", 4) == 0 || strncmp(header->identification, "PWAD", 4) == 0) {
            header->numlumps = LittleLong(header->numlumps);
            header->infotableofs = LittleLong(header->infotableofs);
            size_t length = header->numlumps * sizeof(FileLump);

            if (header->infotableofs + length <= data.size()) {
                const FileLump* fileinfo = (const FileLump*)(data.data() + header->infotableofs);
                int i;
                for (i = 0; i < header->numlumps; i++, fileinfo++) {
                    if (fileinfo->filepos < 0 || fileinfo->filepos > header->infotableofs ||
                        fileinfo->filepos + fileinfo->size > header->infotableofs) {
                        break;
                    }
                }
                if (i == header->numlumps) return header;
            }
        }
    }

    return nullptr;
}

const FileLump* WadInfo::lumpForName(const char* name) {
    const uint8_t* buffer = (const uint8_t*)this;
    const FileLump* f = (const FileLump*)(buffer + infotableofs);
    for (size_t i = 0; i < numlumps; i++, f++)
        if (!strncmp(f->name, name, 8)) return f;

    return nullptr;
}

struct WadTable {
    WadTable(const char* identifier) {
        std::memcpy(header.identification, identifier, 4);
        header.infotableofs = sizeof(header);
        header.numlumps = 0;
    }

    void addPWADTableLump(std::string_view name, std::span<uint8_t> data) {
        int lumpnum;

        if (name.length() > 8) {
            throw std::runtime_error("W_AddLump: wrong parameters.");
            return;
        }

        lumpnum = header.numlumps;

        if (!name.empty()) {
            auto& lump = lumps.emplace_back();
            std::memcpy(lump.name, name.data(), 8);
            lump.size = data.size();
            lump.filepos = header.infotableofs;

            header.numlumps++;
        }

        if (!data.empty()) {
            this->data.insert(this->data.end(), data.begin(), data.end());
            header.infotableofs += data.size();
        }
    }

    WadInfo header;
    std::vector<FileLump> lumps;
    std::vector<char> data;
};

static void demoExNewLine(WadTable& table) {
    const char* separator = "\n";
    table.addPWADTableLump({}, {(uint8_t*)separator, 1});
}

static void demoExAddPort(WadTable& table) {
    table.addPWADTableLump("PORTNAME", {(uint8_t*)project::STRING, strlen(project::STRING)});
}

static void demoExAddParams(WadTable& table, Game* game) {
    std::string iwad;
    std::string pwads;

    for (auto* wad : WadManager::get()->getWadList()) {
        std::string& target = wad->getHeader().m_identification == "IWAD" ? iwad : pwads;
        target += "\"" + std::filesystem::path(wad->getPath()).filename().string() + "\" ";
    }

    std::string args;
    if (!iwad.empty()) args += "-iwad " + iwad;
    if (!pwads.empty()) args += "-file " + pwads;

    if (game->hasDemoCompatibility()) {
        args += "-complevel " + std::to_string((int)game->m_compLevel);
    }

    // doom 1.2 does not store these params in header
    if (game->m_compLevel == doom_12_compatibility) {
        if (game->m_respawnParam) args += "-respawn ";

        if (game->m_fastParam) args += "-fast ";

        if (game->m_nomonsters) args += "-nomonsters ";
    }

    if (args.empty()) return;

    table.addPWADTableLump("CMDLINE", {(uint8_t*)args.data(), args.size()});
}

void DemoManager::writeFooter() {
    WadTable tbl("PWAD");

    demoExNewLine(tbl);
    demoExNewLine(tbl);

    demoExAddPort(tbl);
    demoExNewLine(tbl);

    demoExAddParams(tbl, m_game);
    demoExNewLine(tbl);

    writeToDemo({(uint8_t*)&tbl.header, sizeof(tbl.header)});
    writeToDemo({(uint8_t*)tbl.data.data(), tbl.data.size()});
    writeToDemo({(uint8_t*)tbl.lumps.data(), tbl.header.numlumps * sizeof(FileLump)});
}

}