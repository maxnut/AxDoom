#include "game.hpp"
#include "defs.hpp"
#include "doom/event.hpp"
#include "doom/fixed.hpp"
#include "doom/info.hpp"
#include "doom/items.hpp"
#include "doom/map_format.hpp"
#include "doom/skill_info.hpp"
#include "doom/sounds.hpp"
#include "doom/specials.hpp"
#include "doom/tables.hpp"
#include "doom/type.hpp"
#include "events.hpp"
#include "options.hpp"
#include "wad_manager.hpp"
#include <format>
#include <sstream>
#include <variant>

#ifdef _WIN32
#define stricmp _stricmp
#else
#define stricmp strcasecmp
#endif

namespace doom {

void Game::tick(bool paused) {
    if (paused) {
        m_input.update();
        glfwPollEvents();
    } else {
        while (m_gameAction != ga_nothing) {
            switch (m_gameAction) {
            case ga_completed: {
                doCompleted();
                break;
            }
            case ga_worlddone: {
                doWorldDone();
                break;
            }
            case ga_victory: {
                startFinale();
                break;
            }
            default:
                break;
            }
        }

        if (!m_demoPlayback) {
            m_ticCmdBuilder.responder();
            for (auto& event : m_input.getEvents()) {
                if (!std::holds_alternative<Key>(event.m_button)) continue;
                Key key = std::get<Key>(event.m_button);
                m_cheatsManager.responder(key, event.m_down);
            }
        }

        TicCmd& cmd = m_ticCmdBuilder.m_localCmds[m_consolePlayer][m_gameTic % BACKUPTICS];
        if (m_demoPlayback) {
            m_demoManager.tryPlaybackOneTick(cmd);
        } else {
            m_ticCmdBuilder.buildTicCmd(cmd);
            if (m_demoRecording) m_demoManager.writeTicCmd(cmd);
        }

        m_input.update();
        glfwPollEvents();

        for (size_t i = 0; i < m_playerInfo.size(); i++) {
            if (!m_playerInfo[i].m_inGame) continue;
            m_players[i].cmd = cmd;
        }

        switch (m_gameState) {
        case GS_LEVEL:
            m_playManager.tick();
            break;
        case GS_INTERMISSION:
            m_intermissionScreen.tick();
            break;
        case GS_FINALE:
            m_finaleScreen.tick();
            break;
        default:
            break;
        }

        m_messageManager.tick();
    }

    updateSounds();

    m_ticCmdBuilder.m_mouseLookY = 0;

    m_gameTic++;
}

void Game::loadMap(int episode, int map, bool newGame, bool reborn) {
    loadMap(*WadManager::get()->getMap(episode, map), newGame, reborn);
}

void Game::loadMap(wad::Map& map, bool newGame, bool reborn) {
    if (!map.isLoaded()) WadManager::get()->loadMap(map);

    if (newGame) {
        leave_data = LeaveData();
        m_rng.clear();
    }

    if (reborn) {
        for (auto& p : m_players) p.playerstate = PST_REBORN;
    }

    stopSounds();

    m_totalLive = 0;
    m_totalKills = 0;
    m_totalItems = 0;
    m_totalSecret = 0;
    m_playerStarts.fill({});
    m_playerInfo.fill({});
    m_mobjList.clear();
    m_playManager = PlayManager(this);
    m_playerInfo.front().m_inGame = true;
    m_ticCmdBuilder.m_doubleCarry.fill(0);
    m_dirtyHeightSectors.clear();
    m_dirtyOtherSectors.clear();
    m_dirtySidedefs.clear();
    m_gameState = GameState::GS_LEVEL;

    m_map = Map(this, map);
    m_mapInfoManager.updateMapInfo();

    m_mobjList.reserve(m_map.m_things.size());

    for (auto& thing : m_map.m_things) {
        if (!isDoomnumAllowed(thing.type)) continue;
        // Although all resources of the Wolf SS have been removed
        // off the BFG Edition, there is still one left in MAP33.
        // Replace with a Former Human instead.
        // if (bfgedition && allow_incompatibility && mt->type == 84)
        //     thing.type = 3004;
        auto mobj = m_playManager.spawnMapThing(thing);
    }

    spawnBrainTargets();

    m_playManager.buildMobjThingIDList();

    m_map.spawnSpecials();

    m_map.mapEnd();

    m_dirtyHeightSectors.reserve(m_map.m_sectors.size() / 2);
    m_dirtyOtherSectors.reserve(m_map.m_sectors.size() / 2);

    assert(m_players[m_consolePlayer].mo);
    assert(m_players[m_displayPlayer].mo);

    for (auto& p : m_players) {
        if (p.playerstate == PST_DEAD) p.playerstate = PST_REBORN;
        if (!p.mo) continue;
        p.playerHealth = p.mo->health;
    }

    if (!hasDemoCompatibility() && !hasMBFFeatures()) {
        m_boomBaseTic = m_gameTic;
    }

    playSong(m_map.m_episode, m_map.m_mapNum);

    events::mapLoaded();
}

DoomGame::DoomGame()
    : Game() {
    m_mobjInfo.reserve(DOOM_NUMMOBJTYPES);
    m_mobjTypeZero = DOOM_MT_ZERO;
    m_mapFormat = std::make_unique<DoomMapFormat>(this);

    m_states.insert(m_states.begin(), g_doomStates.begin(), g_doomStates.end());
    m_spritenames.insert(m_spritenames.begin(), g_doomSpritenames.begin(), g_doomSpritenames.end());
    m_sfx.insert(m_sfx.begin(), g_doomSfx.begin(), g_doomSfx.end());
    for (size_t i = 0; i < DOOM_NUMMUSIC; i++) {
        m_music.push_back(g_doomMusic[i]);
    }
    m_weaponInfo = std::span<WeaponInfo>(g_doomWeaponInfo);

    m_sfx.resize(500);
    // Everything from here up to 500 is reserved for future use.

    // Free slots for DEHEXTRA. Priorities should be overridden by user.
    // There is a gap present to accomodate Eternity Engine - see their commit
    // @ https://github.com/team-eternity/eternity/commit/b8fb8f71 - which  means
    // I must use desginated initializers, or else supply an exact number of dummy
    // entries to pad it out. Not sure which would be uglier to maintain. -SH
    m_sfx.push_back({"dsfre000", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre001", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre002", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre003", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre004", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre005", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre006", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre007", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre008", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre009", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre010", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre011", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre012", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre013", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre014", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre015", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre016", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre017", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre018", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre019", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre020", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre021", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre022", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre023", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre024", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre025", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre026", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre027", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre028", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre029", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre030", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre031", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre032", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre033", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre034", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre035", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre036", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre037", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre038", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre039", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre040", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre041", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre042", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre043", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre044", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre045", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre046", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre047", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre048", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre049", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre050", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre051", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre052", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre053", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre054", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre055", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre056", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre057", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre058", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre059", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre060", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre061", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre062", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre063", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre064", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre065", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre066", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre067", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre068", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre069", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre070", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre071", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre072", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre073", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre074", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre075", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre076", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre077", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre078", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre079", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre080", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre081", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre082", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre083", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre084", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre085", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre086", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre087", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre088", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre089", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre090", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre091", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre092", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre093", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre094", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre095", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre096", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre097", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre098", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre099", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre100", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre101", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre102", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre103", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre104", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre105", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre106", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre107", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre108", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre109", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre110", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre111", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre112", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre113", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre114", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre115", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre116", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre117", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre118", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre119", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre120", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre121", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre122", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre123", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre124", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre125", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre126", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre127", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre128", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre129", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre130", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre131", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre132", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre133", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre134", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre135", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre136", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre137", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre138", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre139", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre140", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre141", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre142", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre143", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre144", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre145", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre146", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre147", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre148", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre149", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre150", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre151", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre152", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre153", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre154", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre155", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre156", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre157", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre158", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre159", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre160", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre161", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre162", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre163", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre164", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre165", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre166", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre167", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre168", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre169", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre170", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre171", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre172", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre173", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre174", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre175", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre176", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre177", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre178", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre179", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre180", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre181", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre182", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre183", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre184", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre185", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre186", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre187", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre188", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre189", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre190", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre191", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre192", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre193", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre194", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre195", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre196", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre197", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre198", 127, 0, -1, {}, 0, 0, ""});
    m_sfx.push_back({"dsfre199", 127, 0, -1, {}, 0, 0, ""});

    for (auto& doomInfo : g_doomMobjInfo) {
        m_mobjInfo.emplace_back(doomInfo);
    }

    m_mobjInfo[MT_WOLFSS].m_droppeditem = MT_CLIP;
    m_mobjInfo[MT_POSSESSED].m_droppeditem = MT_CLIP;
    m_mobjInfo[MT_SHOTGUY].m_droppeditem = MT_SHOTGUN;
    m_mobjInfo[MT_CHAINGUY].m_droppeditem = MT_CHAINGUN;

    m_mobjInfo[MT_VILE].m_flags2 = MF2_SHORTMRANGE | MF2_DMGIGNORED | MF2_NOTHRESHOLD;
    m_mobjInfo[MT_CYBORG].m_flags2 =
        MF2_NORADIUSDMG | MF2_HIGHERMPROB | MF2_RANGEHALF | MF2_FULLVOLSOUNDS | MF2_E2M8BOSS | MF2_E4M6BOSS;
    m_mobjInfo[MT_SPIDER].m_flags2 = MF2_NORADIUSDMG | MF2_RANGEHALF | MF2_FULLVOLSOUNDS | MF2_E3M8BOSS | MF2_E4M8BOSS;
    m_mobjInfo[MT_SKULL].m_flags2 = MF2_RANGEHALF;
    m_mobjInfo[MT_FATSO].m_flags2 = MF2_MAP07BOSS1;
    m_mobjInfo[MT_BABY].m_flags2 = MF2_MAP07BOSS2;
    m_mobjInfo[MT_BRUISER].m_flags2 = MF2_E1M8BOSS;
    m_mobjInfo[MT_UNDEAD].m_flags2 = MF2_LONGMELEE | MF2_RANGEHALF;

    m_mobjInfo[MT_BRUISER].m_projectile_group = PG_BARON;
    m_mobjInfo[MT_KNIGHT].m_projectile_group = PG_BARON;

    m_mobjInfo[MT_BRUISERSHOT].m_altspeed = 20 * FRACUNIT;
    m_mobjInfo[MT_HEADSHOT].m_altspeed = 20 * FRACUNIT;
    m_mobjInfo[MT_TROOPSHOT].m_altspeed = 20 * FRACUNIT;

    for (size_t i = S_SARG_RUN1; i <= S_SARG_PAIN2; ++i) {
        m_states[i].m_flags |= STATEF_SKILL5FAST;
    }

    m_wpPistol = wp_pistol;
    m_wpFist = wp_fist;
    m_wpChainsaw = wp_chainsaw;
    m_nullState = S_NULL;
    m_sfxSawup = sfx_sawup;
    m_sfxTelept = sfx_telept;
    m_sfxStnmov = sfx_stnmov;
    m_sfxStnmovPlats = sfx_stnmov;
    m_sfxSwtchn = sfx_swtchn;
    m_sfxSwtchx = sfx_swtchx;
    m_sfxDorcls = sfx_dorcls;
    m_sfxDoropn = sfx_doropn;
    m_sfxDorlnd = sfx_dorcls;
    m_sfxPstart = sfx_pstart;
    m_sfxPstop = sfx_pstop;
    m_sfxItemup = sfx_itemup;
    m_sfxPistol = sfx_pistol;
    m_sfxOof = sfx_oof;
    m_sfxMenu = sfx_pstop;
    m_sfxSecret = sfx_secret;
    m_sfxRevive = sfx_slop;
    m_sfxConsole = sfx_radio;
    m_thrustFactor = 100;
    m_skyFlatName = "F_SKY1";
    m_mtPlayer = MT_PLAYER;
    m_mtBloodSplatter = MT_NULL;
    m_mtTfog = MT_TFOG;
    m_mtBlood = MT_BLOOD;
    m_mtSkullPop = MT_NULL;
    m_jump = 8;
    m_fuzzyAimShift = 20;
    m_doorNormal = DoorType::normal;
    m_doorOpen = DoorType::openDoor;
    m_doorRaiseIn5Mins = DoorType::waitRaiseDoor;

    m_playerClasses[PCLASS_NULL].m_normalState = S_PLAY;
    m_playerClasses[PCLASS_NULL].m_runState = S_PLAY_RUN1;
    m_playerClasses[PCLASS_NULL].m_fireWeaponState = S_PLAY_ATK1;
    m_playerClasses[PCLASS_NULL].m_attackState = S_PLAY_ATK1;
    m_playerClasses[PCLASS_NULL].m_attackEndState = S_PLAY_ATK2;

    reloadDefaults();

    for (auto& deh : WadManager::get()->getDehackedLumps()) {
        // std::ofstream orcodio("orcodio.deh");
        // orcodio << deh;
        std::stringstream ss(deh);
        m_dehManager.processDehacked(ss, true);
    }

    m_dehManager.postProcessDehacked();

    initSpriteDefs();
    initSounds();

    loadMapInfo();
    initSkills(g_doomSkillInfos);
    setGameSkill(3);
}

Game::Game()
    : m_rng(false, *this)
    , m_ticCmdBuilder(this) {
    m_playerClasses[PCLASS_NULL] = PlayerClass{
        .m_armorIncrement = {0},
        .m_autoArmorSave = 0,
        .m_armorMax = 0,

        .m_forwardMove = {0x19, 0x32},
        .m_sideMove = {0x18, 0x28},
        .m_strollerThreshold = 0x19,
        .m_turboThreshold = 0x32,
    };

    m_playerClasses[PCLASS_FIGHTER] = PlayerClass{
        .m_armorIncrement = {25 * FRACUNIT, 20 * FRACUNIT, 15 * FRACUNIT, 5 * FRACUNIT},
        .m_autoArmorSave = 15 * FRACUNIT,
        .m_armorMax = 100 * FRACUNIT,

        .m_forwardMove = {0x1D, 0x3C},
        .m_sideMove = {0x1B, 0x3B},
        .m_strollerThreshold = 0x1D,
        .m_turboThreshold = 0x3C,

        .m_normalState = HEXEN_S_FPLAY,
        .m_runState = HEXEN_S_FPLAY_RUN1,
        .m_fireWeaponState = HEXEN_S_FPLAY_ATK1,
        .m_attackState = HEXEN_S_FPLAY_ATK1,
        .m_attackEndState = HEXEN_S_FPLAY_ATK2,
    };

    m_playerClasses[PCLASS_CLERIC] = PlayerClass{
        .m_armorIncrement = {10 * FRACUNIT, 25 * FRACUNIT, 5 * FRACUNIT, 20 * FRACUNIT},
        .m_autoArmorSave = 10 * FRACUNIT,
        .m_armorMax = 90 * FRACUNIT,

        .m_forwardMove = {0x19, 0x32},
        .m_sideMove = {0x18, 0x28},
        .m_strollerThreshold = 0x19,
        .m_turboThreshold = 0x32,

        .m_normalState = HEXEN_S_CPLAY,
        .m_runState = HEXEN_S_CPLAY_RUN1,
        .m_fireWeaponState = HEXEN_S_CPLAY_ATK1,
        .m_attackState = HEXEN_S_CPLAY_ATK1,
        .m_attackEndState = HEXEN_S_CPLAY_ATK3,
    };

    m_playerClasses[PCLASS_MAGE] = PlayerClass{
        .m_armorIncrement = {5 * FRACUNIT, 15 * FRACUNIT, 10 * FRACUNIT, 25 * FRACUNIT},
        .m_autoArmorSave = 5 * FRACUNIT,
        .m_armorMax = 80 * FRACUNIT,

        .m_forwardMove = {0x16, 0x2E},
        .m_sideMove = {0x15, 0x25},
        .m_strollerThreshold = 0x16,
        .m_turboThreshold = 0x2D,

        .m_normalState = HEXEN_S_MPLAY,
        .m_runState = HEXEN_S_MPLAY_RUN1,
        .m_fireWeaponState = HEXEN_S_MPLAY_ATK1,
        .m_attackState = HEXEN_S_MPLAY_ATK1,
        .m_attackEndState = HEXEN_S_MPLAY_ATK2,
    };

    m_playerClasses[PCLASS_PIG] = PlayerClass{
        .m_armorIncrement = {0},
        .m_autoArmorSave = 0,
        .m_armorMax = 5 * FRACUNIT,

        .m_forwardMove = {0x18, 0x31},
        .m_sideMove = {0x17, 0x27},
        .m_strollerThreshold = 0x18,
        .m_turboThreshold = 0x31,

        .m_normalState = HEXEN_S_PIGPLAY,
        .m_runState = HEXEN_S_PIGPLAY_RUN1,
        .m_fireWeaponState = HEXEN_S_PIGPLAY_ATK1,
        .m_attackState = HEXEN_S_PIGPLAY_ATK1,
        .m_attackEndState = HEXEN_S_PIGPLAY_ATK1,
    };

    int episode = (WadManager::get()->getGameMode() == registered || WadManager::get()->getGameMode() == retail) ? 2
        : WadManager::get()->getGameMode() == commercial                                                         ? 3
                                                                                                                 : 1;

    for (const wad::Switch& sw : WadManager::get()->getSwitchList()) {
        if (!(isHexen() || sw.m_episode <= episode)) continue;
        if (!sw.m_episode) break;

        auto tex1 = WadManager::get()->getTexture(sw.m_name1);
        auto tex2 = WadManager::get()->getTexture(sw.m_name2);

        if (!tex1.m_texture || !tex2.m_texture) continue;

        m_switchList.push_back(tex1);
        m_switchList.push_back(tex2);
    }

    m_fineTangent = g_doomFineTangent;
    m_fineSine = g_doomFineSine;
    m_tanToAngle = g_doomTanToAngle;
    m_fineCosine = m_fineSine.data() + (FINEANGLES / 4);
}

Subsector* Game::pointInSubsector(Fixed x, Fixed y) {
    int nodenum = m_map.m_nodes.size() - 1;

    // special case for trivial maps (single subsector, no nodes)
    if (m_map.m_nodes.size() == 0) {
        return &m_map.m_subsectors.front();
    }

    size_t i = 0;
    while (!(nodenum & NF_SUBSECTOR)) {
        nodenum = m_map.m_nodes[nodenum].children[m_mapFormat->pointOnSide(x, y, m_map.m_nodes.at(nodenum))];
        i++;
    }
    return &m_map.m_subsectors[nodenum & ~NF_SUBSECTOR];
}

bool Game::isDoomnumAllowed(short type) {
    // Do not spawn cool, new monsters if !commercial
    if (!isRaven() && WadManager::get()->getGameMode() != commercial) {
        switch (type) {
        case 64: // Archvile
        case 65: // Former Human Commando
        case 66: // Revenant
        case 67: // Mancubus
        case 68: // Arachnotron
        case 69: // Hell Knight
        case 71: // Pain Elemental
        case 84: // Wolf SS
        case 88: // Boss Brain
        case 89: // Boss Shooter
            return false;
        }
    }

    return true;
}

void Game::playerReborn(int player) {
    std::array<int, MAX_MAXPLAYERS> frags;
    int killcount;
    int itemcount;
    int secretcount;
    int maxkilldiscount; //e6y
    unsigned int worldTimer;

    Player& p = m_players[player];

    frags = p.frags;
    killcount = p.killcount;
    itemcount = p.itemcount;
    secretcount = p.secretcount;
    maxkilldiscount = p.maxkilldiscount; //e6y
    worldTimer = p.worldTimer;

    // killough 3/10/98,3/21/98: preserve cheats across idclev
    {
        int cheats = p.cheats;
        p = Player();
        p.cheats = cheats;
    }

    p.frags = frags;
    p.killcount = killcount;
    p.itemcount = itemcount;
    p.secretcount = secretcount;
    p.maxkilldiscount = maxkilldiscount; //e6y
    p.worldTimer = worldTimer;
    // p.pclass = PlayerClass[player];

    p.usedown = p.attackdown = true; // don't do anything immediately
    p.playerstate = PST_LIVE;
    p.playerHealth = m_initialHealth;
    p.setInitialInventory(this);

    p.lookdir = 0;
    // localQuakeHappening[player] = false;
    if (player == m_consolePlayer) {
        // SB_Start();             // refresh the status bar
        // inv_ptr = 0;            // reset the inventory pointer
        // curpos = 0;
    }

    // levels_completed = 0;
}

static unsigned spriteNameHash(const std::string& s) {
    return (unsigned)((s)[0] - ((s)[1] * 3 - (s)[3] * 2 - (s)[2]) * 2);
}

void Game::initSpriteDefs() {
    struct Hash {
        int index, next;
    };
    std::vector<Hash> hash;
    auto& spriteLumps = WadManager::get()->getSprites();
    m_spriteDefs.resize(m_spritenames.size());
    hash.resize(spriteLumps.size());
    for (auto& entry : hash) {
        entry.index = -1;
    }

    for (size_t i = 0; i < spriteLumps.size(); i++) {
        auto& sprite = spriteLumps[i];
        int j = spriteNameHash(sprite.m_lump->m_name) % spriteLumps.size();
        hash[i].next = hash[j].index;
        hash[j].index = i;
    }

    auto installSpriteLump =
        [&](int idx, unsigned int frame, char rot, bool flipped, std::array<SpriteFrame, 30>& sprtemp, int& maxFrame) {
            unsigned int rotation;

            if (rot >= '0' && rot <= '9') {
                rotation = rot - '0';
            } else if (rot >= 'A') {
                rotation = rot - 'A' + 10;
            } else {
                rotation = 17;
            }

            if (frame >= sprtemp.size() || rotation > 16) {
                throw std::runtime_error(std::format("Bad frame characters in sprite {}", idx));
            }

            if ((int)frame > maxFrame) {
                maxFrame = frame;
            }

            if (rotation == 0) { // the lump should be used for all rotations
                for (int r = 14; r >= 0; r -= 2) {
                    if (sprtemp[frame].m_idx[r] == -1) {
                        sprtemp[frame].m_idx[r] = idx;
                        if (flipped) {
                            sprtemp[frame].m_flip |= (1 << r);
                        }
                        sprtemp[frame].m_rotate = false; //jff 4/24/98 if any subbed, rotless
                    }
                }
                return;
            }

            // the lump is only used for one rotation

            if (rotation <= 8) {
                rotation = (rotation - 1) * 2;
            } else {
                rotation = (rotation - 9) * 2 + 1;
            }

            if (sprtemp[frame].m_idx[rotation] == -1) {
                sprtemp[frame].m_idx[rotation] = idx;
                if (flipped) {
                    sprtemp[frame].m_flip |= (1 << rotation);
                }
                sprtemp[frame].m_rotate = true; //jff 4/24/98 only change if rot used
            }
        };

    for (size_t i = 0; i < m_spriteDefs.size(); i++) {
        const std::string& spritename = m_spritenames[i];
        if (spritename.empty()) continue;

        int j = hash[spriteNameHash(spritename) % spriteLumps.size()].index;
        if (j < 0) continue;

        std::array<SpriteFrame, 30> sprtemp;
        int maxFrame = -1;
        for (auto& entry : sprtemp) entry.m_flip = 0;

        do {
            auto& entry = spriteLumps[j];
            if (!((entry.m_lump->m_name[0] ^ spritename[0]) | (entry.m_lump->m_name[1] ^ spritename[1]) |
                  (entry.m_lump->m_name[2] ^ spritename[2]) | (entry.m_lump->m_name[3] ^ spritename[3]))) {
                installSpriteLump(j, entry.m_lump->m_name[4] - 'A', entry.m_lump->m_name[5], false, sprtemp, maxFrame);
                if (entry.m_lump->m_name[6]) {
                    installSpriteLump(
                        j, entry.m_lump->m_name[6] - 'A', entry.m_lump->m_name[7], true, sprtemp, maxFrame);
                }
            }
        } while ((j = hash[j].next) >= 0);

        if (!(++maxFrame)) continue;

        for (size_t frame = 0; frame < maxFrame; frame++) {
            auto& entry = sprtemp[frame];
            switch (entry.m_rotate) {
            case -1:
                break;
            case 0: {
                for (size_t rot = 1; rot < 16; rot++) {
                    entry.m_idx[rot] = entry.m_idx[0];
                }

                if (entry.m_flip & 1) {
                    entry.m_flip = 0xFFFF;
                }
                break;
            }
            case 1: {
                for (size_t rot = 0; rot < 8; rot++) {
                    auto& entry = sprtemp[frame];
                    if (entry.m_idx[rot * 2 + 1] == -1) {
                        entry.m_idx[rot * 2 + 1] = entry.m_idx[rot * 2];
                        if (entry.m_flip & (1 << (rot * 2))) {
                            entry.m_flip |= 1 << (rot * 2 + 1);
                        }
                    }
                    if (entry.m_idx[rot * 2] == -1) {
                        entry.m_idx[rot * 2] = entry.m_idx[rot * 2 + 1];
                        if (entry.m_flip & (1 << (rot * 2 + 1))) {
                            entry.m_flip |= 1 << (rot * 2);
                        }
                    }
                }
                for (size_t rot = 0; rot < 16; rot++) {
                    if (entry.m_idx[rot] == -1) {
                        throw std::runtime_error(
                            std::format("Sprite {} frame {} is missing rotations", m_spritenames[i], frame + 'A'));
                    }
                }
                break;
            }
            }
        }

        for (size_t frame = 0; frame < maxFrame; frame++) {
            auto& entry = sprtemp[frame];
            if (entry.m_rotate != -1) continue;
            entry.m_idx.fill(0);
            entry.m_flip = 0;
            entry.m_rotate = 0;
        }

        m_spriteDefs[i].m_spriteFrames.insert(
            m_spriteDefs[i].m_spriteFrames.begin(), sprtemp.begin(), sprtemp.begin() + maxFrame);
    }
}

void Game::initSounds() {
    for (auto& info : m_sfx) {
        if (info.name.empty()) continue;
        auto opt = WadManager::get()->getSound(info.name);
        if (!opt) continue;
        info.data = *opt;
    }
}

int Game::getPlayerID(Player* player) {
    if (!player) return -1;

    for (int i = 0; i < m_players.size(); i++) {
        if (&m_players[i] == player) return i;
    }
    return -1;
}

int Game::getTerrainType(const std::string& flat) const {
    if (auto it = m_terrainTypes.find(flat); it != m_terrainTypes.end()) {
        return it->second;
    }
    return 0;
}

void Game::resetWalkcam() {
    if (!m_walkCamera.type) return;

    m_walkCamera.PrevX = m_walkCamera.x;
    m_walkCamera.PrevY = m_walkCamera.y;
    m_walkCamera.PrevZ = m_walkCamera.z;
    m_walkCamera.PrevAngle = m_walkCamera.angle;
    m_walkCamera.PrevPitch = m_walkCamera.pitch;
}

void Game::resetViewInterpolation() {
    m_noInterpolateView = true;
}

void Game::interpolateView(Player* player, Fixed frac) {
    static Mobj* oviewer;
    int quake_intensity = 1;
    Mobj* mo = player->mo.get();

    // dboolean NoInterpolate = dsda_CameraPaused() || dsda_PausedViaMenu();
    bool NoInterpolate = false;

    // quake_intensity = dsda_IntConfig(dsda_config_quake_intensity);

    // viewplayer = player;

    if (mo != oviewer || NoInterpolate) {
        resetViewInterpolation();
        oviewer = mo;
    }

    if (NoInterpolate) frac = FRACUNIT;
    m_ticVars.frac = frac;

    if (m_movementSmooth) {
        if (m_noInterpolateView) {
            m_noInterpolateView = false;

            player->prev_viewz = player->viewz;
            player->prev_viewangle = mo->angle;
            player->prev_viewpitch = player->getPitch();

            resetWalkcam();
        }

        if (m_walkCamera.type != 2) {
            m_viewX = mo->PrevX + Fixed::mul(frac, mo->x - mo->PrevX);
            m_viewY = mo->PrevY + Fixed::mul(frac, mo->y - mo->PrevY);
            m_viewZ = player->prev_viewz + Fixed::mul(frac, player->viewz - player->prev_viewz);
        } else {
            m_viewX = m_walkCamera.PrevX + Fixed::mul(frac, m_walkCamera.x - m_walkCamera.PrevX);
            m_viewY = m_walkCamera.PrevY + Fixed::mul(frac, m_walkCamera.y - m_walkCamera.PrevY);
            m_viewZ = m_walkCamera.PrevZ + Fixed::mul(frac, m_walkCamera.z - m_walkCamera.PrevZ);
        }

        if (m_walkCamera.type) {
            m_viewAngle = m_walkCamera.PrevAngle + Fixed::mul(frac, m_walkCamera.angle - m_walkCamera.PrevAngle);
            m_viewPitch = m_walkCamera.PrevPitch + Fixed::mul(frac, m_walkCamera.pitch - m_walkCamera.PrevPitch);
        } else {
            // m_viewAngle = player->prev_viewangle + Fixed::mul(frac, R_SmoothPlaying_Get(player) - player->prev_viewangle); TODO smooth playing
            m_viewAngle = player->prev_viewangle + Fixed::mul(frac, (mo->angle) - player->prev_viewangle);
            m_viewPitch = player->prev_viewpitch + Fixed::mul(frac, player->getPitch() - player->prev_viewpitch);
        }
    } else {
        if (m_walkCamera.type != 2) {
            m_viewX = mo->x;
            m_viewY = mo->y;
            m_viewZ = player->viewz;
        } else {
            m_viewX = m_walkCamera.x;
            m_viewY = m_walkCamera.y;
            m_viewZ = m_walkCamera.z;
        }
        if (m_walkCamera.type) {
            m_viewAngle = m_walkCamera.angle;
            m_viewPitch = m_walkCamera.pitch;
        } else {
            // m_viewAngle = R_SmoothPlaying_Get(player);
            m_viewAngle = mo->angle;
            // m_viewPitch = dsda_PlayerPitch(player);
            m_viewPitch = (-(Angle)(player->lookdir * ANG1 / M_PI));
        }
    }

    // if (localQuakeHappening[displayplayer] && !dsda_Paused()) {
    //     static int x_displacement;
    //     static int y_displacement;
    //     static int last_leveltime = -1;

    //     if (leveltime != last_leveltime) {
    //         int intensity = localQuakeHappening[displayplayer];

    //         x_displacement = ((M_Random() % (intensity << 2)) - (intensity << 1)) << FRACBITS;
    //         y_displacement = ((M_Random() % (intensity << 2)) - (intensity << 1)) << FRACBITS;

    //         x_displacement = x_displacement * quake_intensity / 100;
    //         y_displacement = y_displacement * quake_intensity / 100;

    //         last_leveltime = leveltime;
    //     }

    //     m_viewX += x_displacement;
    //     m_viewY += y_displacement;
    // }

    // if (m_movementSmooth) {
    //     didInterp = tic_vars.frac != FRACUNIT;
    //     if (didInterp) {
    //         for (size_t i = numinterpolations - 1; i >= 0; i--) {
    //             R_DoAnInterpolation(i, tic_vars.frac);
    //         }
    //     }
    // }
}

Fixed Game::getTimeFrac(double doomAccumulator) {
    if (!m_movementSmooth) return FRACUNIT;
    Fixed frac = (Fixed)(doomAccumulator * FRACUNIT);
    frac = between(0, FRACUNIT, frac);
    return frac;
}

static const int upViewPitchLimit = -ANG90 + (1 << ANGLETOFINESHIFT);
static const int downViewPitchLimit = ANG90 - (1 << ANGLETOFINESHIFT);

void Game::checkPitch(signed int* pitch) {
    if (*pitch < upViewPitchLimit) *pitch = upViewPitchLimit;

    if (*pitch > downViewPitchLimit) *pitch = downViewPitchLimit;

    (*pitch) >>= 16;
    (*pitch) <<= 16;
}

void Game::reloadDefaults() {
    // Allows PWAD HELP2 screen for DOOM 1 wads.
    // there's no easy way to set it only to complevel 0-2, so
    // I just allowed it for complevel 3 if HELP2 is present
    if ((m_compLevel <= 3) && (WadManager::get()->getGameMode() != commercial) &&
        (WadManager::get()->getGameMode() != shareware) && !isRaven())
        m_pwadHelp2Check = WadManager::get()->pwadLumpExists("HELP2");

    const Options& options = Options::getDefault(this);

    m_weaponRecoil = options.weapon_recoil; // weapon recoil

    m_playerBobbing = 1; // whether player bobs or not

    m_variableFriction = 1;
    m_allowPushers = 1;
    m_monstersRemember = options.monsters_remember; // remember former enemies

    m_monsterInfighting = options.monster_infighting; // killough 7/19/98

    m_dogs = m_netGame ? 0 : options.player_helpers; // killough 7/19/98
    m_dogJumping = options.dog_jumping;

    m_distFriend = options.friend_distance; // killough 8/8/98

    m_monsterBacking = options.monster_backing; // killough 9/8/98

    m_monsterAvoidHazards = options.monster_avoid_hazards; // killough 9/9/98

    m_monsterFriction = options.monster_friction; // killough 10/98

    m_helpFriends = options.help_friends; // killough 9/9/98

    m_monkeys = options.monkeys;

    // jff 1/24/98 reset play mode to command line spec'd version
    // killough 3/1/98: moved to here
    // respawnparm = clrespawnparm;
    // fastparm = clfastparm;
    // nomonsters = clnomonsters;

    for (size_t i = 1; i < MAX_MAXPLAYERS - 1; i++) {
        m_playerInfo[i].m_inGame = false;
    }

    m_consolePlayer = 0;

    if (hasMBFFeatures()) {
        m_comp[comp_telefrag] = options.comp_telefrag;
        m_comp[comp_dropoff] = options.comp_dropoff;
        m_comp[comp_vile] = options.comp_vile;
        m_comp[comp_pain] = options.comp_pain;
        m_comp[comp_skull] = options.comp_skull;
        m_comp[comp_blazing] = options.comp_blazing;
        m_comp[comp_doorlight] = options.comp_doorlight;
        m_comp[comp_model] = options.comp_model;
        m_comp[comp_god] = options.comp_god;
        m_comp[comp_falloff] = options.comp_falloff;
        m_comp[comp_floors] = options.comp_floors;
        m_comp[comp_skymap] = options.comp_skymap;
        m_comp[comp_pursuit] = options.comp_pursuit;
        m_comp[comp_doorstuck] = options.comp_doorstuck;
        m_comp[comp_staylift] = options.comp_staylift;
        m_comp[comp_zombie] = options.comp_zombie;
        m_comp[comp_stairs] = options.comp_stairs;
        m_comp[comp_infcheat] = options.comp_infcheat;
        m_comp[comp_zerotags] = options.comp_zerotags;

        m_comp[comp_moveblock] = options.comp_moveblock;
        m_comp[comp_respawn] = options.comp_respawn;
        m_comp[comp_sound] = options.comp_sound;
        m_comp[comp_666] = options.comp_666;
        m_comp[comp_soul] = options.comp_soul;
        m_comp[comp_maskedanim] = options.comp_maskedanim;
        m_comp[comp_ouchface] = options.comp_ouchface;
        m_comp[comp_maxhealth] = options.comp_maxhealth;
        m_comp[comp_translucency] = options.comp_translucency;
        m_comp[comp_ledgeblock] = options.comp_ledgeblock;
        m_comp[comp_friendlyspawn] = options.comp_friendlyspawn;
        m_comp[comp_voodooscroller] = options.comp_voodooscroller;
        m_comp[comp_reservedlineflag] = options.comp_reservedlineflag;
    }

    compatibility();

    m_demoInsurance = false;

    m_rngSeed += time(nullptr) + m_gameTic;
}

void Game::compatibility() {
    static const struct {
        CompLevel fix; // level at which fix/change was introduced
        CompLevel opt; // level at which fix/change was made optional
    } levels[] = {// comp_telefrag - monsters used to telefrag only on MAP30, now they do it for spawners only
                  {mbf_compatibility, mbf_compatibility},
                  // comp_dropoff - MBF encourages things to drop off of overhangs
                  {mbf_compatibility, mbf_compatibility},
                  // comp_vile - original Doom archville bugs like ghosts
                  {boom_compatibility, mbf_compatibility},
                  // comp_pain - original Doom limits Pain Elementals from spawning too many skulls
                  {boom_compatibility, mbf_compatibility},
                  // comp_skull - original Doom let skulls be spit through walls by Pain Elementals
                  {boom_compatibility, mbf_compatibility},
                  // comp_blazing - original Doom duplicated blazing door sound
                  {boom_compatibility, mbf_compatibility},
                  // e6y: "Tagged doors don't trigger special lighting" handled wrong
                  // http://sourceforge.net/tracker/index.php?func=detail&aid=1411400&group_id=148658&atid=772943
                  // comp_doorlight - MBF made door lighting changes more gradual
                  {boom_compatibility, mbf_compatibility},
                  // comp_model - improvements to the game physics
                  {boom_compatibility, mbf_compatibility},
                  // comp_god - fixes to God mode
                  {boom_compatibility, mbf_compatibility},
                  // comp_falloff - MBF encourages things to drop off of overhangs
                  {mbf_compatibility, mbf_compatibility},
                  // comp_floors - fixes for moving floors bugs
                  {boom_compatibility_compatibility, mbf_compatibility},
                  // comp_skymap
                  {mbf_compatibility, mbf_compatibility},
                  // comp_pursuit - MBF AI change, limited pursuit?
                  {mbf_compatibility, mbf_compatibility},
                  // comp_doorstuck - monsters stuck in doors fix
                  {boom_202_compatibility, mbf_compatibility},
                  // comp_staylift - MBF AI change, monsters try to stay on lifts
                  {mbf_compatibility, mbf_compatibility},
                  // comp_zombie - prevent dead players triggering stuff
                  {lxdoom_1_compatibility, mbf_compatibility},
                  // comp_stairs - see p_floor.c
                  {boom_202_compatibility, mbf_compatibility},
                  // comp_infcheat - FIXME
                  {mbf_compatibility, mbf_compatibility},
                  // comp_zerotags - allow zero tags in wads */
                  {boom_compatibility, mbf_compatibility},
                  // comp_moveblock - enables keygrab and mancubi shots going thru walls
                  {lxdoom_1_compatibility, prboom_2_compatibility},
                  // comp_respawn - objects which aren't on the map at game start respawn at (0,0)
                  {prboom_2_compatibility, prboom_2_compatibility},
                  // comp_sound - see s_sound.c
                  {boom_compatibility_compatibility, prboom_3_compatibility},
                  // comp_666 - emulate pre-Ultimate BossDeath behaviour
                  {ultdoom_compatibility, prboom_4_compatibility},
                  // comp_soul - enables lost souls bouncing (see P_ZMovement)
                  {prboom_4_compatibility, prboom_4_compatibility},
                  // comp_maskedanim - 2s mid textures don't animate
                  {doom_1666_compatibility, prboom_4_compatibility},
                  //e6y
                  // comp_ouchface - Use Doom's buggy "Ouch" face code
                  {prboom_1_compatibility, prboom_6_compatibility},
                  // comp_maxhealth - Max Health in DEH applies only to potions
                  {boom_compatibility_compatibility, prboom_6_compatibility},
                  // comp_translucency - No predefined translucency for some things
                  {boom_compatibility_compatibility, prboom_6_compatibility},
                  // comp_ledgeblock - ground monsters are blocked by ledges
                  {boom_compatibility, mbf21_compatibility},
                  // comp_friendlyspawn - A_Spawn new mobj inherits friendliness
                  {prboom_1_compatibility, mbf21_compatibility},
                  // comp_voodooscroller - Voodoo dolls on slow scrollers move too slowly
                  {mbf21_compatibility, mbf21_compatibility},
                  // comp_reservedlineflag - ML_RESERVED clears extended flags
                  {mbf21_compatibility, mbf21_compatibility}};

    static_assert(sizeof(levels) / sizeof(*levels) == MBF_COMP_TOTAL, "consistency error");

    for (size_t i = 0; i < sizeof(levels) / sizeof(*levels); i++)
        if (m_compLevel < levels[i].opt) m_comp[i] = (m_compLevel < levels[i].fix);

    // These options were deoptionalized in mbf21
    if (isMBF21()) {
        m_comp[comp_moveblock] = 0;
        m_comp[comp_sound] = 0;
        m_comp[comp_666] = 0;
        m_comp[comp_maskedanim] = 0;
        m_comp[comp_ouchface] = 0;
        m_comp[comp_maxhealth] = 0;
        m_comp[comp_translucency] = 0;
    }

    e6yCompatibility(); //e6y

    if (!hasMBFFeatures()) {
        m_monsterInfighting = 1;
        m_monsterBacking = 0;
        m_monsterAvoidHazards = 0;
        m_monsterFriction = 0;
        m_helpFriends = 0;

        m_dogs = 0;
        m_dogJumping = 0;

        m_monkeys = 0;
    }
}

void Game::e6yCompatibility() {
    m_dehManager.applyCompatibility();

    if (!m_playbackName.empty()) {
        //         int i; TODO ?
        //         dsda_arg_t* arg;

        //         //"2.4.8.2" -> 0x02040802
        //         arg = dsda_Arg(dsda_arg_emulate);
        //         if (arg->found) {
        //             unsigned int emulated_version = 0;
        //             int b[4], k = 1;
        //             memset(b, 0, sizeof(b));
        //             sscanf(arg->value.v_string, "%d.%d.%d.%d", &b[0], &b[1], &b[2], &b[3]);
        //             for (i = 3; i >= 0; i--, k *= 256) {
        // // #ifdef RANGECHECK
        // //                 if (b[i] >= 256)
        // //                     I_Error("Wrong version number of package: %s", PROJECT_VERSION);
        // // #endif
        //                 emulated_version += b[i] * k;
        //             }

        //             for (i = 0; i < PC_MAX; i++) {
        //                 m_game->m_prboomComp[i].state =
        //                     (emulated_version >= m_game->m_prboomComp[i].minver && emulated_version < m_game->m_prboomComp[i].maxver);
        //             }
        //         }

        // TODO flags
        // for (size_t i = 0; i < PC_MAX; i++) {
        //     if (dsda_Flag(m_prboomComp[i].arg_id))
        //         m_prboomComp[i].state = true;
        // }
    }

    m_crossSubsectorFunc = [&](int num) { return m_map.crossSubsectorPrBoom(num); };
    if (!m_prboomComp[PC_FORCE_LXDOOM_DEMO_COMPATIBILITY].state) {
        if (hasDemoCompatibility()) {
            m_crossSubsectorFunc = [&](int num) { return m_map.crossSubsectorDoom(num); };
        }

        switch (m_compLevel) {
        default:
            break;
        case boom_compatibility_compatibility:
        case boom_201_compatibility:
        case boom_202_compatibility:
        case mbf_compatibility:
        case mbf21_compatibility:
            m_crossSubsectorFunc = [&](int num) { return m_map.crossSubsectorBoom(num); };
            break;
        }
    }
}

Game::AudioParams Game::computeSpatialAudio(const Mobj* listener, const SoundOrigin* source, float baseVolume) {
    AudioParams out;
    Fixed approx_dist;
    Fixed adx;
    Fixed ady;
    Angle angle;

    constexpr int CLIPPING_DIST = 1200 * 0x10000;
    constexpr int STEREO_SWING = 96 * 0x10000;
    constexpr int CLOSE_DIST = 160 * 0x10000;
    constexpr int ATTENUATOR = (CLIPPING_DIST - CLOSE_DIST) >> FRACBITS;

    // calculate the distance to sound origin
    //  and clip it if necessary
    adx = abs(listener->x - source->getX());
    ady = abs(listener->y - source->getY());

    // From _GG1_ p.428. Appox. eucledian distance fast.
    approx_dist = adx + ady - ((adx < ady ? adx : ady) >> 1);

    if (/*m_map != 8 && */ approx_dist > CLIPPING_DIST) {
        return {0, 0.5f, 1.f};
    }

    // angle of source to listener
    angle = pointToAngle2(listener->x, listener->y, source->getX(), source->getY());

    if (angle > listener->angle)
        angle = angle - listener->angle;
    else
        angle = angle + (0xffffffff - listener->angle);

    angle.m_value >>= ANGLETOFINESHIFT;

    // stereo separation
    int sep = 128 - (Fixed::mul(STEREO_SWING, m_fineSine[angle]) >> FRACBITS);
    float pan = (sep - 32.0f) / (224.0f - 32.0f);
    out.pan = 1.f - std::clamp(pan, 0.0f, 1.0f);

    // volume calculation
    if (approx_dist < CLOSE_DIST) {
        out.volume = baseVolume;
    } /*else if (gamemap == 8) {
        if (approx_dist > S_CLIPPING_DIST)
            approx_dist = S_CLIPPING_DIST;

        *vol = 15 + ((snd_SfxVolume - 15) * ((S_CLIPPING_DIST - approx_dist) >> FRACBITS)) / S_ATTENUATOR;
    } */
    else {
        // distance effect
        float volume = (baseVolume * ((CLIPPING_DIST - approx_dist) >> FRACBITS)) / ATTENUATOR;
        out.volume = volume;
    }

    Mobj* mo = m_players[m_displayPlayer].mo.get();

    if (mo && source->getX() == mo->x && source->getY() == mo->y) {
        out.pan = 0.5f;
    }

    return out;
}

Mobj* Game::getSoundListener() {
    static std::shared_ptr<Mobj> dummy = std::make_shared<Mobj>(this);

    if (m_players[m_displayPlayer].mo) {
        return m_players[m_displayPlayer].mo.get();
    }
    return dummy.get();
}

void Game::startSound(SoundOrigin* origin, int sfxId, int loopTimeout) {
    startSoundAtVolume(origin, sfxId, isRaven() ? 127 : settings::get<int>("sfx.volume", 80), loopTimeout);
}

void Game::startLineSound(Linedef* line, SoundOrigin* origin, int sfxId, int loopTimeout) {
    if (line && line->frontsector && line->frontsector->flags & SECF_SILENT) {
        return;
    }
    startSound(origin, sfxId, loopTimeout);
}

void Game::startSectorSound(Sector* sector, int sfxId, int loopTimeout) {
    if (sector->flags & SECF_SILENT) {
        return;
    }

    startSound(&sector->soundorg, sfxId, loopTimeout);
}

void Game::startVoidSound(int sfxId, int loopTimeout) {
    startSoundAtVolume(nullptr, sfxId, isRaven() ? 127 : settings::get<int>("sfx.volume", 80), loopTimeout);
}

void Game::startSoundAtVolume(SoundOrigin* origin, int sfxId, int volume, int loopTimeout) {
    if (m_soundsThisFrame >= settings::get("sfx.max_per_frame", 32)) return;

    sfxId &= ~PICKUP_SOUND;

    if (sfxId == sfx_None) return;

    SfxInfo& info = m_sfx[sfxId];
    if (!info.data.m_sound.frameCount) return;

    if (m_playingSounds.size() >= settings::get("sfx.max_playing", 32)) {
        if (auto it = std::find_if(m_playingSounds.begin(),
                                   m_playingSounds.end(),
                                   [origin, &info](PlayingSound& ps) { return ps.m_priority < info.priority; });
            it != m_playingSounds.end()) {
            StopSound(it->m_sound);
            UnloadSoundAlias(it->m_sound);
        } else {
            return;
        }
    }

    Mobj* listener = getSoundListener();
    auto cloned = LoadSoundAlias(info.data.m_sound);

    if (origin) {
        AudioParams params = computeSpatialAudio(listener, origin, volume / 127.f);
        if (params.volume == 0) return;
        SetSoundVolume(cloned, params.volume);
        SetSoundPitch(cloned, params.pitch);
        SetSoundPan(cloned, params.pan);
        SetSoundLooping(cloned, loopTimeout > 0);

        // only allow one sound per origin
        std::erase_if(m_playingSounds, [origin](PlayingSound& ps) {
            if (ps.m_origin != origin) return false;
            StopSound(ps.m_sound);
            UnloadSoundAlias(ps.m_sound);
            return true;
        });
    } else {
        SetSoundVolume(cloned, volume / 127.f);
        SetSoundPitch(cloned, 1.f);
        SetSoundPan(cloned, 0.5f);
        SetSoundLooping(cloned, loopTimeout > 0);
    }

    std::shared_ptr<Mobj> keepAliveRef = nullptr;
    if (origin) {
        if (auto mobj = dyn_cast<Mobj>(origin)) {
            keepAliveRef = Mobj::ref(mobj);
        }
    }

    PlaySound(cloned);

    m_playingSounds.emplace_back(cloned, loopTimeout > 0, loopTimeout, volume, info.priority, origin, keepAliveRef);
    m_soundsThisFrame++;
}

void Game::spawnBrainTargets() {
    // find all the target spots
    m_brainTargets.clear();
    m_brain.targeton = 0;
    m_brain.easy = 0; // killough 3/26/98: always init easy to 0

    for (auto& thinker : m_playManager.m_thinkers[th_all]) {
        if (auto m = dyn_cast<Mobj>(thinker.get())) {
            if (m->type == MT_BOSSTARGET) { // killough 2/7/98: remove limit on icon landings:
                m_brainTargets.push_back(m);
            }
        }
    }
}

Fixed Game::degToSlope(Fixed a) {
    if (a >= 0) {
        return a.toAngle().toSlope(*this);
    }
    return Angle(-(int)a.toAngle()).toSlope(*this);
}

void Game::loadMapInfo() {
    addOriginalEpisodes();
    m_mapInfoManager.loadDoomMapInfo();
    m_mapInfoManager.loadUMapInfo();
    m_mapInfoManager.addCustomEpisodes();
}

void Game::initSkills(std::span<SkillInfo> original) {
    size_t i = 0;
    auto& dmi = m_mapInfoManager.getDoomMapInfo();

    bool clear_skills = (dmi.m_skills.size() && dmi.skills_cleared);

    int numSkills = (clear_skills ? 0 : 5) + dmi.m_skills.size();
    m_skillInfos.resize(numSkills);

    if (!clear_skills) {
        const SkillInfo* original_skill_infos;

        for (i = 0; i < 5; ++i) m_skillInfos[i] = original[i];
    }

    for (size_t j = 0; j < dmi.m_skills.size(); j++) {
        auto& skill = dmi.m_skills[j];
        if (!stricmp(skill.unique_id, "baby")) {
            m_mapInfoManager.copySkillInfo(0, skill);
            --i;
            --numSkills;
        } else if (!stricmp(skill.unique_id, "easy")) {
            m_mapInfoManager.copySkillInfo(1, skill);
            --i;
            --numSkills;
        } else if (!stricmp(skill.unique_id, "normal")) {
            m_mapInfoManager.copySkillInfo(2, skill);
            --i;
            --numSkills;
        } else if (!stricmp(skill.unique_id, "hard")) {
            m_mapInfoManager.copySkillInfo(3, skill);
            --i;
            --numSkills;
        } else if (!stricmp(skill.unique_id, "nightmare")) {
            m_mapInfoManager.copySkillInfo(4, skill);
            --i;
            --numSkills;
        } else
            m_mapInfoManager.copySkillInfo(i + j, skill);
    }
}

void Game::addEpisode(
    const std::string& mapLump, const std::string& name, const std::string& picName, char key, bool vanilla) {
    auto& episode = m_episodes.emplace_back(mapLump, name, picName, key, vanilla, m_mapInfoManager.nameToMap(mapLump));
    if (!episode.m_map)
        throw std::runtime_error(std::format("Cannot evaluate start map for episode {} (map {})", name, mapLump));
}

void Game::addOriginalEpisodes() {
    if (isHeretic()) {
        addEpisode("e1m1", "CITY OF THE DAMNED", "", 'c', true);
        addEpisode("e2m1", "HELL'S MAW", "", 'h', true);
        addEpisode("e3m1", "THE DOME OF D'SPARIL", "", 't', true);

        if (WadManager::get()->getGameMode() == retail) {
            addEpisode("e4m1", "THE OSSUARY", "", 't', true);
            addEpisode("e5m1", "THE STAGNANT DEMESNE", "", 't', true);
        }
    } else if (isHexen()) {
        addEpisode("map01", "FIGHTER", "", 'f', true);
        addEpisode("map01", "CLERIC", "", 'c', true);
        addEpisode("map01", "MAGE", "", 'm', true);
    } else if (WadManager::get()->getGameMode() != commercial /* && gamemission != tc_chex*/) {
        addEpisode("e1m1", "", "M_EPI1", 'k', true);
        addEpisode("e2m1", "", "M_EPI2", 't', true);
        addEpisode("e3m1", "", "M_EPI3", 'i', true);

        if (WadManager::get()->getGameMode() == retail &&
            (m_compLevel >= ultdoom_compatibility || WadManager::get()->pwadLumpExists("E4M1")))
            addEpisode("e4m1", "", "M_EPI4", 't', true);
    }
}

void Game::setGameSkill(int skill) {
    m_skillInfo = &m_skillInfos[skill];
    m_skillInfoIdx = skill;
    if (m_respawnParam && !m_skillInfo->respawn_time) m_skillInfo->respawn_time = 12;

    if (m_fastParam) m_skillInfo->flags |= SI_FAST_MONSTERS;

    bool fast_pending = !!(m_skillInfo->flags & SI_FAST_MONSTERS);

    if (isHexen()) {
        return;
    }

    // if (isHeretic()) {
    //     for (i = 0; MonsterMissileInfo[i].type != -1; i++) {
    //         mobjinfo[MonsterMissileInfo[i].type].speed = MonsterMissileInfo[i].speed[fast_pending] << FRACBITS;
    //     }

    //     return;
    // }

    if (m_wasFast != fast_pending) { /* only change if necessary */
        for (auto& info : m_mobjInfo)
            if (info.m_altspeed != NO_ALTSPEED) {
                std::swap(info.m_speed, info.m_altspeed);
            }

        if ((m_wasFast = fast_pending)) {
            for (auto& state : m_states)
                if (state.m_flags & STATEF_SKILL5FAST && (state.m_tics != 1 || hasDemoCompatibility()))
                    state.m_tics >>= 1; // don't change 1->0 since it causes cycles
        } else {
            for (auto& state : m_states)
                if (state.m_flags & STATEF_SKILL5FAST) state.m_tics <<= 2;
        }
    }
}

void Game::doCompleted() {
    // R_ResetColorMap();

    // if (hexen)
    //     totalleveltimes = players[consoleplayer].worldTimer;
    // else
    //     totalleveltimes += leveltime - leveltime % 35;
    // ++levels_completed;

    m_gameAction = ga_nothing;

    // for (size_t i = 0; i < m_maxPlayers; i++)
    //     if (m_playerInfo[i].m_inGame) G_PlayerFinishLevel(i); // take away cards and stuff

    // AM_Stop(false);

    // e6y_G_DoCompleted();
    // dsda_WatchLevelCompletion();

    auto& iinfo = m_intermissionScreen.wminfo;

    assert(m_map.m_episode > 0);
    assert(m_map.m_mapNum > 0);

    iinfo.nextep = iinfo.epsd = m_map.m_episode - 1;
    iinfo.last = m_map.m_mapNum - 1;

    m_mapInfoManager.updateLastMapInfo();

    int behavior;
    m_mapInfoManager.prepareIntermission(behavior);

    if (behavior & DC_VICTORY) {
        m_gameAction = ga_victory;
        return;
    }

    m_mapInfoManager.updateNextMapInfo();
    iinfo.maxkills = m_totalKills;
    iinfo.maxitems = m_totalItems;
    iinfo.maxsecret = m_totalSecret;
    iinfo.maxfrags = 0;
    iinfo.pnum = m_consolePlayer;

    for (size_t i = 0; i < m_maxPlayers; i++) {
        iinfo.plyr[i].in = m_playerInfo[i].m_inGame;
        auto& pl = m_players[i];
        iinfo.plyr[i].skills = pl.killcount;
        iinfo.plyr[i].sitems = pl.itemcount;
        iinfo.plyr[i].ssecret = pl.secretcount;
        iinfo.plyr[i].stime = m_playManager.m_levelTime;
        std::memcpy(iinfo.plyr[i].frags.data(), pl.frags.data(), sizeof(iinfo.plyr[i].frags));
    }

    // iinfo.totaltimes = totalleveltimes;

    m_gameState = GS_INTERMISSION;
    // automap_active = false;

    if (!(m_mapInfoManager.flags & MI_INTERMISSION)) {
        worldDone();
    } else {
        m_intermissionScreen.start();
    }
}

void Game::exitLevel(int position) {
    m_secretExit = false;
    m_gameAction = ga_completed;
    leave_data.position = position;
    leave_data.map = 0;
    leave_data.flags = 0;
    leave_data.angle = 0;
}

void Game::secretExitLevel(int position) {
    m_secretExit = false;
    m_gameAction = ga_completed;
    leave_data.position = position;
    leave_data.map = 0;
    leave_data.flags = 0;
    leave_data.angle = 0;
}

void Game::worldDone() {
    m_gameAction = ga_worlddone;

    if (m_secretExit) m_players[m_consolePlayer].didsecret = true;

    int doneBehavior = m_mapInfoManager.prepareFinale();

    if (doneBehavior & WD_VICTORY) {
        // if (dsda_Flag(dsda_arg_chain_episodes)) {
        auto map = m_mapInfoManager.nextMap();

        if (map->getEpisode() != 1 || map->getMapNumber() != 1) {
            int i;

            for (i = 0; i < m_maxPlayers; ++i)
                if (m_playerInfo[i].m_inGame) m_players[i].playerstate = PST_DEAD;

            m_intermissionScreen.wminfo.nextep = map->getEpisode() - 1;
            m_intermissionScreen.wminfo.next = map->getMapNumber() - 1;

            return;
        }
        // }

        m_gameAction = ga_victory;

        return;
    }

    if (doneBehavior & WD_START_FINALE) {
        startFinale();

        return;
    }
}

void Game::doWorldDone() {
    m_gameState = GS_LEVEL;
    loadMap(m_intermissionScreen.wminfo.nextep + 1, m_intermissionScreen.wminfo.next + 1, false, false);
    m_gameAction = ga_nothing;
}

void Game::startFinale() {
    m_gameAction = ga_nothing;
    m_gameState = GS_FINALE;

    MusicEnum mus;
    switch (WadManager::get()->getGameMode()) {
    case shareware:
    case registered:
    case retail:
        mus = mus_victor;
        break;
    default:
        mus = mus_read_m;
        break;
    }

    playSong(mus, true);

    m_finaleScreen.start();
}

static inline int wrap(int i, int w) {
    while (i < 0) i += w;
    return i % w;
}

static MusicEnum mapMusic(int episode, int map, bool heretic) {
    MusicEnum ret = mus_None;

    if (WadManager::get()->getGameMode() == commercial)
        ret = (MusicEnum)(mus_runnin + wrap(map - 1, DOOM_MUSINFO - mus_runnin));
    else {
        static const int spmus[] = {
            mus_e3m4, mus_e3m2, mus_e3m3, mus_e1m5, mus_e2m7, mus_e2m4, mus_e2m6, mus_e2m5, mus_e1m9};

        if (heretic)
            ret =
                (MusicEnum)(heretic_mus_e1m1 + wrap((episode - 1) * 9 + map - 1, HERETIC_NUMMUSIC - heretic_mus_e1m1));
        else if (episode < 4)
            ret = (MusicEnum)(mus_e1m1 + wrap((episode - 1) * 9 + map - 1, mus_runnin - mus_e1m1));
        else
            ret = (MusicEnum)(spmus[wrap(map - 1, 9)]);
    }
    return ret;
}

void Game::playSong(int episode, int map, bool looping, bool heretic) {
    playSong(mapMusic(episode, map, heretic), looping);
}

void Game::playSong(MusicEnum song, bool looping) {
    if (song == mus_None || song == m_musicPlaying) return;
    events::stopSong();

    m_musicPlaying = song;

    auto& info = m_music[song];
    std::string name = "D_" + std::string(info.name);
    std::string nameUpper = name;
    std::transform(name.begin(), name.end(), nameUpper.begin(), ::toupper);
    info.data = WadManager::get()->getLumpData(nameUpper);
    if (info.data.empty()) return;
    events::playSong(info.data, true);
}

bool Game::playSong(const std::string& lumpname, bool looping) {
    events::stopSong();

    if (!WadManager::get()->lumpExists(lumpname)) {
        return false;
    }

    m_musicPlaying = mus_custom;

    auto& info = m_music.back();
    std::string nameUpper = lumpname;
    std::transform(lumpname.begin(), lumpname.end(), nameUpper.begin(), ::toupper);
    info.data = WadManager::get()->getLumpData(nameUpper);
    if (info.data.empty()) return false;
    events::playSong(info.data, true);
    return true;
}

void Game::stopSong() {
    events::stopSong();
}

bool Game::finaleShortcut() const {
    return m_mapFormat->zdoom && leave_data.map == LEAVE_VICTORY;
}

void Game::updateSounds() {
    std::erase_if(m_playingSounds, [&](PlayingSound& sound) {
        if (sound.m_looping && --sound.m_loopTime < 0) {
            StopSound(sound.m_sound);
        }

        if (!IsSoundPlaying(sound.m_sound)) {
            UnloadSoundAlias(sound.m_sound);
            return true;
        }

        if (sound.m_origin) {
            AudioParams params = computeSpatialAudio(getSoundListener(), sound.m_origin, sound.m_volume / 127.f);

            SetSoundVolume(sound.m_sound, params.volume);
            SetSoundPitch(sound.m_sound, params.pitch);
            SetSoundPan(sound.m_sound, params.pan);
        }

        return false;
    });

    m_soundsThisFrame = 0;
}

void Game::stopSounds() {
    for (auto& sound : m_playingSounds) {
        StopSound(sound.m_sound);
        UnloadSoundAlias(sound.m_sound);
    }
    m_playingSounds.clear();
}

}