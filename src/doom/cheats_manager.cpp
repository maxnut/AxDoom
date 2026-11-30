#include "cheats_manager.hpp"
#include "doom/defs.hpp"
#include "doom/map_types.hpp"
#include "doom/mobj.hpp"
#include "doom/game.hpp"
#include "doom/play/thinker.hpp"
#include "doom/strings.hpp"
#include "events.hpp"
#include "utils.hpp"
#include "wad_manager.hpp"
#include <cctype>
#include <format>
#include <variant>

#define PLAYER Player* plyr = &game->m_players[game->m_consolePlayer]

namespace doom {

CheatsManager::CheatsManager(Game* game)
    : m_game(game) {
    m_cheats = {
        CHEAT("idmus", "Change music", cht_always, mus, -2, false),
        CHEAT("idchoppers", "Chainsaw", not_demo, choppers, 0, false),
        CHEAT("iddqd", "God mode", not_classic_demo, god, 0, false),
        CHEAT("idkfa", "Ammo & Keys", not_demo, kfa, 0, false),
        CHEAT("idfa", "Ammo", not_demo, fa, 0, false),
        CHEAT("idspispopd", "No Clipping 1", not_classic_demo, noclip, 0, false),
        CHEAT("idclip", "No Clipping 2", not_classic_demo, noclip, 0, false),
        CHEAT("idbeholdh", "Invincibility", not_demo, health, 0, false),
        CHEAT("idbeholdm", "Invincibility", not_demo, megaarmour, 0, false),
        CHEAT("idbeholdv", "Invincibility", not_demo, pw, pw_invulnerability, false),
        CHEAT("idbeholds", "Berserk", not_demo, pw, pw_strength, false),
        CHEAT("idbeholdi", "Invisibility", not_demo, pw, pw_invisibility, false),
        CHEAT("idbeholdr", "Radiation Suit", not_demo, pw, pw_ironfeet, false),
        CHEAT("idbeholda", "Auto-map", cht_always, pw, pw_allmap, false),
        CHEAT("idbeholdl", "Lite-Amp Goggles", cht_always, pw, pw_infrared, false),
        CHEAT("idbehold", "BEHOLD menu", cht_always, behold, 0, false),
        CHEAT("idclev", "Level Warp", not_demo | not_menu, clev, -2, false),
        CHEAT("idclev", "Level Warp", not_demo | not_menu, clev0, 0, false),
        CHEAT("idmypos", NULL, cht_always, mypos, 0, false),
        CHEAT("idrate", "Frame rate", cht_always, rate, 0, false),
        // phares
        CHEAT("tntcomp", NULL, not_demo, comp, -2, false),
        CHEAT("tntcomp", NULL, not_demo, comp0, 0, false),
        CHEAT("skill", NULL, not_demo, skill, -1, false),
        CHEAT("skill", NULL, not_demo, skill0, 0, false),
        // jff 2/01/98 kill all monsters
        CHEAT("tntem", NULL, not_demo, massacre, 0, false),
        // killough 2/07/98: moved from am_map.c
        CHEAT("iddt", "Map cheat", cht_always, ddt, 0, true),
        CHEAT("iddst", NULL, cht_always, revealSecret, 0, true),
        CHEAT("iddkt", NULL, cht_always, revealKill, 0, true),
        CHEAT("iddit", NULL, cht_always, revealItem, 0, true),
        // killough 2/07/98: HOM autodetector
        CHEAT("tnthom", NULL, cht_always, hom, 0, false),
        // killough 2/16/98: generalized key cheats
        CHEAT("tntkey", NULL, not_demo, tntkey, 0, false),
        CHEAT("tntkeyr", NULL, not_demo, tntkeyx, 0, false),
        CHEAT("tntkeyy", NULL, not_demo, tntkeyx, 0, false),
        CHEAT("tntkeyb", NULL, not_demo, tntkeyx, 0, false),
        CHEAT("tntkeyrc", NULL, not_demo, tntkeyxx, it_redcard, false),
        CHEAT("tntkeyyc", NULL, not_demo, tntkeyxx, it_yellowcard, false),
        CHEAT("tntkeybc", NULL, not_demo, tntkeyxx, it_bluecard, false),
        CHEAT("tntkeyrs", NULL, not_demo, tntkeyxx, it_redskull, false),
        CHEAT("tntkeyys", NULL, not_demo, tntkeyxx, it_yellowskull, false),
        // killough 2/16/98: end generalized keys
        CHEAT("tntkeybs", NULL, not_demo, tntkeyxx, it_blueskull, false),
        // Ty 04/11/98 - Added TNTKA
        CHEAT("tntka", NULL, not_demo, k, 0, false),
        // killough 2/16/98: generalized weapon cheats
        CHEAT("tntweap", NULL, not_demo, tntweap, 0, false),
        CHEAT("tntweap", NULL, not_demo, tntweapx, -1, false),
        CHEAT("tntammo", NULL, not_demo, tntammo, 0, false),
        // killough 2/16/98: end generalized weapons
        CHEAT("tntammo", NULL, not_demo, tntammox, -1, false),
        // killough 2/21/98: smart monster toggle
        CHEAT("tntsmart", NULL, not_demo, smart, 0, false),
        // killough 2/21/98: pitched sound toggle
        CHEAT("tntpitch", NULL, cht_always, pitch, 0, false),
        // killough 2/21/98: reduce RSI injury by adding simpler alias sequences:
        // killough 2/21/98: same as tntammo
        CHEAT("tntamo", NULL, not_demo, tntammo, 0, false),
        // killough 2/21/98: same as tntammo
        CHEAT("tntamo", NULL, not_demo, tntammox, -1, false),
        // killough 3/6/98: -fast toggle
        CHEAT("tntfast", NULL, not_demo, fast, 0, false),
        // phares 3/10/98: toggle variable friction effects
        CHEAT("tntice", NULL, not_demo, friction, 0, false),
        // phares 3/10/98: toggle pushers
        CHEAT("tntpush", NULL, not_demo, pushers, 0, false),

        // [RH] Monsters don't target
        CHEAT("notarget", NULL, not_demo, notarget, 0, false),
        // fly mode is active
        CHEAT("fly", NULL, not_demo, fly, 0, false),

        // heretic
        CHEAT("quicken", NULL, not_classic_demo, god, 0, false),
        CHEAT("ponce", NULL, not_demo, resetHealth, 0, false),
        CHEAT("kitty", NULL, not_classic_demo, noclip, 0, false),
        CHEAT("massacre", NULL, not_demo, massacre, 0, false),
        CHEAT("rambo", NULL, not_demo, fa, 0, false),
        CHEAT("skel", NULL, not_demo, k, 0, false),
        CHEAT("gimme", NULL, not_demo, artifact, -2, false),
        CHEAT("shazam", NULL, not_demo, tome, 0, false),
        CHEAT("engage", NULL, not_demo | not_menu, clev, -2, false),
        CHEAT("ravmap", NULL, cht_always, ddt, 0, true),
        CHEAT("cockadoodledoo", NULL, not_demo, chicken, 0, false),

        // hexen
        CHEAT("satan", NULL, not_classic_demo, god, 0, false),
        CHEAT("clubmed", NULL, not_demo, resetHealth, 0, false),
        CHEAT("butcher", NULL, not_demo, massacre, 0, false),
        CHEAT("nra", NULL, not_demo, fa, 0, false),
        CHEAT("indiana", NULL, not_demo, inventory, 0, false),
        CHEAT("locksmith", NULL, not_demo, k, 0, false),
        CHEAT("sherlock", NULL, not_demo, puzzle, 0, false),
        CHEAT("casper", NULL, not_classic_demo, noclip, 0, false),
        CHEAT("shadowcaster", NULL, not_demo, pclass, -1, false),
        CHEAT("visit", NULL, not_demo | not_menu, clev, -2, false),
        CHEAT("init", NULL, not_demo, init, 0, false),
        CHEAT("puke", NULL, not_demo, script, -2, false),
        CHEAT("mapsco", NULL, cht_always, ddt, 0, true),
        CHEAT("deliverance", NULL, not_demo, chicken, 0, false),
    };
}

void CheatsManager::responder(ButtonEvent event) {
    if (std::holds_alternative<Key>(event.m_button) && event.m_down) findCheats((int)std::get<Key>(event.m_button));

    auto& v = settings::getKeyFor(Keybind::CheatAvj);
    auto& player = m_game->m_players[m_game->m_consolePlayer];

    if (event.m_down && cheatAllowed(not_demo)) {
        for (auto variant : v) {
            if (event.m_button == variant) {
                player.mo->momz = 1000 * FRACUNIT / player.mo->info->m_mass;
            }
        }
    }
}

void CheatsManager::activateCheat(const std::string& code) {
    for (auto& cheat : m_cheats) {
        if (cheat.cheat != code) continue;
        if (cheat.arg < 0) continue;
        if (!cheatAllowed(cheat.when)) continue;
        cheat.func(m_game, {cheat.arg});
        events::cheatActivated(cheat);
        return;
    }
}

bool CheatsManager::findCheats(int key) {
    bool ret = false;

    key = std::tolower(key);

    for (auto& cheat : m_cheats) {
        if (!cheatAllowed(cheat.when)) continue;
        if (cheat.chars_read < cheat.cheat.length()) {
            // still reading characters from the cheat code
            // and verifying.  reset back to the beginning
            // if a key is wrong

            if (key == cheat.cheat[cheat.chars_read]) {
                ++cheat.chars_read;
            } else if (key == cheat.cheat[0]) {
                cheat.chars_read = 1;
            } else
                cheat.chars_read = 0;

            cheat.param_chars_read = 0;
        } else if (cheat.param_chars_read < -cheat.arg) {
            // we have passed the end of the cheat sequence and are
            // entering parameters now

            cheat.parameter_buf[cheat.param_chars_read] = key;

            ++cheat.param_chars_read;

            // affirmative response
            ret = 1;
        }

        if (cheat.chars_read >= cheat.cheat.length() && cheat.param_chars_read >= -cheat.arg) {
            std::vector<int> argbuf;
            if (cheat.param_chars_read) {
                for (size_t i = 0; i < (-cheat.arg); i++) {
                    argbuf.push_back(cheat.parameter_buf[i]);
                }

                cheat.func(m_game, argbuf);
                events::cheatActivated(cheat);
            } else {
                // call cheat handler
                cheat.func(m_game, {cheat.arg});
                events::cheatActivated(cheat);

                if (cheat.repeatable) {
                    --cheat.chars_read;
                }
            }
            if (!cheat.repeatable) cheat.chars_read = cheat.param_chars_read = 0;
            ret = true;
        }
    }
    return ret;
}

bool CheatsManager::cheatAllowed(CheatWhen when) {
    return !(when & not_demo && (m_game->m_demoRecording || m_game->m_demoPlayback));
}

void CheatsManager::mus(Game* game, std::vector<int> args) {
    if (!isdigit(args[0]) || !isdigit(args[1])) return;
    int epsd, map;

    if (WadManager::get()->getGameMode() == commercial) {
        epsd = 1; //jff was 0, but espd is 1-based
        map = (args[0] - '0') * 10 + args[1] - '0';
    } else {
        epsd = args[0] - '0';
        map = args[1] - '0';
    }
    game->playSong(epsd, map);
}

void CheatsManager::choppers(Game* game, std::vector<int> args) {
    PLAYER;
    plyr->weaponowned[wp_chainsaw] = true;
    plyr->powers[pw_invulnerability] = true;
    game->m_messageManager.addMessage(s_STSTR_CHOPPERS);
}

void CheatsManager::god(Game* game, std::vector<int> args) {
    if (game->m_demoRecording) {
        game->m_ticCmdBuilder.queueExCmdGod();
        return;
    }

    PLAYER;
    if (!plyr) return;

    // dead players are first respawned at the current position
    if (plyr->playerstate == PST_DEAD) {
        signed int an;
        Thing mt = {};

        game->m_map.mapStart();
        mt.x = plyr->mo->x;
        mt.y = plyr->mo->y;
        mt.angle = (plyr->mo->angle + ANG45 / 2) * (uint64_t)45 / ANG45;
        mt.type = game->m_consolePlayer + 1;
        mt.options = 1; // arbitrary non-zero value
        game->m_playManager.spawnPlayer(mt, game->m_consolePlayer);
        // plyr = game->m_playerInfo[game->m_consolePlayer].m_player;

        // reset view to center (heretic / hexen)
        plyr->lookdir = 0;

        // spawn a teleport fog
        an = plyr->mo->angle >> ANGLETOFINESHIFT;
        game->m_playManager.spawnMobj(plyr->mo->x + 20 * game->m_fineCosine[an],
                                      plyr->mo->y + 20 * game->m_fineSine[an],
                                      plyr->mo->z + TELEFOGHEIGHT,
                                      game->m_mtTfog);
        plyr->mo->startSound(game->m_sfxRevive);
        game->m_map.mapEnd();
    }

    plyr->cheats ^= CF_GODMODE;
    if (plyr->cheats & CF_GODMODE) {
        plyr->playerHealth = game->m_godHealth; // Ty 03/09/98 - deh

        plyr->mo->health = game->m_godHealth;
        game->m_messageManager.addMessage(s_STSTR_DQDON);
    } else {
        game->m_messageManager.addMessage(s_STSTR_DQDOFF);
    }

    // if (game->isRaven())
    //     SB_Start();
}

void CheatsManager::fa(Game* game, std::vector<int> args) {
    PLAYER;
    GameMode gameMode = WadManager::get()->getGameMode();
    int i;

    if (game->isHexen()) {
        for (i = 0; i < NUMARMOR; i++) {
            plyr->armorpoints[i] = game->m_playerClasses[plyr->pclass].m_armorIncrement[i];
        }
        for (i = 0; i < HEXEN_NUMWEAPONS; i++) {
            plyr->weaponowned[i] = true;
        }
        for (i = 0; i < NUMMANA; i++) {
            plyr->ammo[i] = MAX_MANA;
        }
    } else {
        if (!plyr->backpack) {
            for (i = 0; i < NUMAMMO; i++) plyr->maxammo[i] *= 2;
            plyr->backpack = true;
        }

        plyr->armorpoints[ARMOR_ARMOR] = game->m_idfaArmor; // Ty 03/09/98 - deh
        plyr->armortype = game->m_idfaArmorClass; // Ty 03/09/98 - deh

        // You can't own weapons that aren't in the game // phares 02/27/98
        for (i = 0; i < NUMWEAPONS; i++)
            if (!(((i == wp_plasma || i == wp_bfg) && gameMode == shareware) ||
                  (i == wp_supershotgun && gameMode != commercial)))
                plyr->weaponowned[i] = true;

        for (i = 0; i < NUMAMMO; i++)
            if (i != am_cell || gameMode != shareware) plyr->ammo[i] = plyr->maxammo[i];

        game->m_messageManager.addMessage(s_STSTR_FAADDED);
    }
}

void CheatsManager::k(Game* game, std::vector<int> args) {
    PLAYER;
    for (size_t i = 0; i < NUMCARDS; i++)
        if (!plyr->cards[i]) // only print message if at least one key added
        { // however, caller may overwrite message anyway
            plyr->cards[i] = true;
            game->m_messageManager.addMessage("Keys Added");
        }

    // heretic - reset status bar
    // SB_Start();
}

void CheatsManager::kfa(Game* game, std::vector<int> args) {
    k(game, args);
    fa(game, args);
    game->m_messageManager.addMessage(s_STSTR_KFAADDED);
}

void CheatsManager::noclip(Game* game, std::vector<int> args) {
    if (game->m_demoRecording) {
        game->m_ticCmdBuilder.queueExCmdNoClip();
        return;
    }
    PLAYER;
    game->m_messageManager.addMessage((plyr->cheats ^= CF_NOCLIP) & CF_NOCLIP ? s_STSTR_NCON : s_STSTR_NCOFF);
}

void CheatsManager::pw(Game* game, std::vector<int> args) {
    PLAYER;
    int pw = args[0];
    if (plyr->powers[pw])
        plyr->powers[pw] = pw != pw_strength && pw != pw_allmap; // killough
    else {
        plyr->givePower(pw);
        if (pw != pw_strength) plyr->powers[pw] = -1; // infinite duration -- killough
    }
    game->m_messageManager.addMessage(s_STSTR_BEHOLDX);
}

void CheatsManager::behold(Game* game, std::vector<int> args) {
    game->m_messageManager.addMessage(s_STSTR_BEHOLD);
}

void CheatsManager::clev0(Game* game, std::vector<int> args) {
    std::string mapName =
        utils::vanillaMapLumpName(game->m_map.m_episode, game->m_map.m_mapNum, game->m_mapFormat->map99);

    auto next = game->m_mapInfoManager.nextMap();
    if (next)
        game->m_messageManager.addMessage(std::format("Current: {}, next: {}", mapName, next->getId()));
    else
        game->m_messageManager.addMessage(std::format("Current: {}", mapName));
}

void CheatsManager::clev(Game* game, std::vector<int> args) {
    if (!isdigit(args[0]) || !isdigit(args[1])) return;
    int epsd, map;
    bool episodic = false;

    if (WadManager::get()->getGameMode() == commercial) {
        epsd = 1; //jff was 0, but espd is 1-based
        map = (args[0] - '0') * 10 + args[1] - '0';
    } else {
        episodic = true;
        epsd = args[0] - '0';
        map = args[1] - '0';
    }

    std::string lumpName;
    game->m_mapInfoManager.mapLumpName(lumpName, epsd, map);

    if (auto m = WadManager::get()->getMap(lumpName)) {
        game->m_messageManager.addMessage(s_STSTR_CLEV);
        game->loadMap(*m, false, true);
    } else {
        game->m_messageManager.addMessage(
            "Map not found: " + (episodic ? std::format("E{}M{}", epsd, map) : std::format("MAP{:02d}", map)));
    }
}

void CheatsManager::mypos(Game* game, std::vector<int> args) {}

void CheatsManager::rate(Game* game, std::vector<int> args) {}

void CheatsManager::comp0(Game* game, std::vector<int> args) {
    if (game->isRaven()) {
        return game->m_messageManager.addMessage(
            std::format("Cheat disabled for {}", game->isHeretic() ? "Heretic" : "Hexen"));
    }

    game->m_messageManager.addMessage(
        std::format("Complevel: {} - {}", (int)game->m_compLevel, comp_lev_str[game->m_compLevel]));
}

void CheatsManager::comp(Game* game, std::vector<int> args) {
    if (game->isRaven()) return;

    int compinput = (args[0] - '0') * 10 + args[1] - '0';

    if (compinput < 0 || compinput >= MAX_COMPATIBILITY_LEVEL || (compinput > 17 && compinput < 21)) {
        game->m_messageManager.addMessage("Invalid complevel");
        return;
    }

    game->m_compLevel = (CompLevel)compinput;
    game->compatibility(); // this is missing options checking
    game->m_messageManager.addMessage(
        std::format("New Complevel: {} - {}", (int)game->m_compLevel, comp_lev_str[game->m_compLevel]));
}

// Get skill strings
static const char* skillStr(Game* game) {
    if (game->isHexen()) {
        auto& p = game->m_playerInfo[game->m_consolePlayer];
        if (p.m_class == PCLASS_FIGHTER)
            return hexen_skill_fighter[game->getSkillIdx()];
        else if (p.m_class == PCLASS_CLERIC)
            return hexen_skill_cleric[game->getSkillIdx()];
        else if (p.m_class == PCLASS_MAGE)
            return hexen_skill_mage[game->getSkillIdx()];
    }

    return game->m_skillInfo->name;
}

static bool isTcGame() {
    return WadManager::get()->getMission() > Mission::pack_nerve;
}

void CheatsManager::skill0(Game* game, std::vector<int> args) {
    if (!isTcGame())
        game->m_messageManager.addMessage(std::format("Skill: {} - {}", game->getSkillIdx() + 1, skillStr(game)));
    else
        game->m_messageManager.addMessage(std::format("Skill: {}", game->getSkillIdx() + 1));
}

void CheatsManager::skill(Game* game, std::vector<int> args) {
    int skill = args[0] - '0';

    if (skill >= 1 && skill <= game->m_skillInfos.size()) {
        game->setGameSkill(skill - 1);

        if (!isTcGame())
            game->m_messageManager.addMessage(std::format("Skill: {} - {}", game->getSkillIdx() + 1, skillStr(game)));
        else
            game->m_messageManager.addMessage(std::format("Skill: {}", game->getSkillIdx() + 1));

        if (!isTcGame())
            game->m_messageManager.addMessage(
                std::format("Next Level Skill: {} - {}", game->getSkillIdx() + 1, skillStr(game)));
        else
            game->m_messageManager.addMessage(std::format("Next Level Skill: {}", game->getSkillIdx() + 1));
    }
}

void CheatsManager::friction(Game* game, std::vector<int> args) {
    game->m_messageManager.addMessage((game->m_variableFriction = !game->m_variableFriction)
                                          ? "Variable Friction enabled"
                                          : "Variable Friction disabled");
}

void CheatsManager::pushers(Game* game, std::vector<int> args) {
    game->m_messageManager.addMessage((game->m_allowPushers = !game->m_allowPushers) ? "Pushers enabled"
                                                                                     : "Pushers disabled");
}

void CheatsManager::massacre(Game* game, std::vector<int> args) {
    // jff 02/01/98 'em' cheat - kill all monsters
    // partially taken from Chi's .46 port
    //
    // killough 2/7/98: cleaned up code and changed to use dprintf;
    // fixed lost soul bug (LSs left behind when PEs are killed)

    int killcount = 0;

    // killough 7/20/98: kill friendly monsters only if no others to kill
    uint64_t mask = MF_FRIEND;
    game->m_map.mapStart();
    auto& list = game->m_playManager.m_thinkers[th_all];
    do
        for (size_t i = 0; i < list.size(); i++) {
            auto& thinker = list[i];
            Mobj* mobj = dyn_cast<Mobj>(thinker.get());
            if (mobj && !(mobj->flags & mask) && // killough 7/20/98
                (mobj->flags & MF_COUNTKILL || mobj->type == MT_SKULL)) { // killough 3/6/98: kill even if PE is dead
                if (mobj->health > 0) {
                    killcount++;
                    mobj->dealDamage(nullptr, nullptr, 10000);
                }
                if (mobj->type == MT_PAIN) {
                    Mobj::painDie(*mobj);
                    mobj->setState(S_PAIN_DIE6);
                }
            }
        }
    while (!killcount&& mask ? mask = 0, 1 : 0); // killough 7/20/98
    game->m_map.mapEnd();
    // killough 3/22/98: make more intelligent about plural
    // Ty 03/27/98 - string(s) *not* externalized
    game->m_messageManager.addMessage(std::format("{} Monster{} Killed", killcount, killcount == 1 ? "" : "s"));
}

void CheatsManager::ddt(Game* game, std::vector<int> args) {
    switch (game->m_cheatsManager.m_iddtState) {
    case IDDTState::Disabled:
        game->m_cheatsManager.m_iddtState = IDDTState::Linedefs;
        break;
    case IDDTState::Linedefs:
        game->m_cheatsManager.m_iddtState = IDDTState::All;
        break;
    case IDDTState::All:
        game->m_cheatsManager.m_iddtState = IDDTState::Disabled;
        break;
    default:
        break;
    }
}

void CheatsManager::revealSecret(Game* game, std::vector<int> args) {}

void CheatsManager::revealKill(Game* game, std::vector<int> args) {}

void CheatsManager::revealItem(Game* game, std::vector<int> args) {}

void CheatsManager::hom(Game* game, std::vector<int> args) {}

void CheatsManager::fast(Game* game, std::vector<int> args) {
    game->m_messageManager.addMessage((game->m_fastParam = !game->m_fastParam) ? "Fast Monsters On"
                                                                               : "Fast Monsters Off");
    game->setGameSkill(game->getSkillIdx());
}

void CheatsManager::tntkey(Game* game, std::vector<int> args) {
    game->m_messageManager.addMessage("Red, Yellow, Blue");
}

void CheatsManager::tntkeyx(Game* game, std::vector<int> args) {
    game->m_messageManager.addMessage("Card, Skull");
}

void CheatsManager::tntkeyxx(Game* game, std::vector<int> args) {
    PLAYER;
    int key = args[0];
    game->m_messageManager.addMessage((plyr->cards[key] = !plyr->cards[key]) ? "Key Added" : "Key Removed");
}

void CheatsManager::tntweap(Game* game, std::vector<int> args) {
    game->m_messageManager.addMessage(WadManager::get()->getGameMode() == commercial ? "Weapon number 1-9"
                                                                                     : "Weapon number 1-8");
}

void CheatsManager::tntweapx(Game* game, std::vector<int> args) {
    int w = args[0] - '1';
    PLAYER;
    auto gamemode = WadManager::get()->getGameMode();

    if ((w == wp_supershotgun && gamemode != commercial) || // killough 2/28/98
        ((w == wp_bfg || w == wp_plasma) && gamemode == shareware))
        return;

    if (w == wp_fist) // make '1' apply beserker strength toggle
        pw(game, {pw_strength});
    else if (w >= 0 && w < NUMWEAPONS) {
        if ((plyr->weaponowned[w] = !plyr->weaponowned[w]))
            game->m_messageManager.addMessage("Weapon Added");
        else {
            game->m_messageManager.addMessage("Weapon Removed");
            if (w == plyr->readyweapon) // maybe switch if weapon removed
                plyr->pendingweapon = plyr->switchWeapon();
        }
    }
}

void CheatsManager::tntammo(Game* game, std::vector<int> args) {
    game->m_messageManager.addMessage("Ammo 1-4, Backpack");
}

void CheatsManager::tntammox(Game* game, std::vector<int> args) {
    PLAYER;
    int a = args[0] - '1';
    if (args[0] == 'b') // Ty 03/27/98 - strings *not* externalized
        if ((plyr->backpack = !plyr->backpack)) {
            game->m_messageManager.addMessage("Backpack Added");
            for (a = 0; a < NUMAMMO; a++) plyr->maxammo[a] <<= 1;
        } else {
            game->m_messageManager.addMessage("Backpack Removed");
            for (a = 0; a < NUMAMMO; a++)
                if (plyr->ammo[a] > (plyr->maxammo[a] >>= 1)) plyr->ammo[a] = plyr->maxammo[a];
        }
    else if (a >= 0 && a < NUMAMMO) // Ty 03/27/98 - *not* externalized
    { // killough 5/5/98: switch plasma and rockets for now -- KLUDGE
        a = a == am_cell ? am_misl : a == am_misl ? am_cell : a; // HACK
        game->m_messageManager.addMessage(
            (plyr->ammo[a] = !plyr->ammo[a]) ? plyr->ammo[a] = plyr->maxammo[a], "Ammo Added" : "Ammo Removed");
    }
}

void CheatsManager::smart(Game* game, std::vector<int> args) {
    game->m_messageManager.addMessage(
        (game->m_monstersRemember = !game->m_monstersRemember) ? "Smart Monsters Enabled" : "Smart Monsters Disabled");
}

void CheatsManager::pitch(Game* game, std::vector<int> args) {}

void CheatsManager::megaarmour(Game* game, std::vector<int> args) {
    PLAYER;
    plyr->armorpoints[ARMOR_ARMOR] = game->m_idfaArmor; // Ty 03/09/98 - deh
    plyr->armortype = game->m_idfaArmorClass; // Ty 03/09/98 - deh
    game->m_messageManager.addMessage(s_STSTR_BEHOLDX);
}

void CheatsManager::health(Game* game, std::vector<int> args) {
    PLAYER;
    if (!(plyr->cheats & CF_GODMODE)) {
        plyr->mo->health = game->m_megaHealth;
        plyr->playerHealth = game->m_megaHealth;
        game->m_messageManager.addMessage(s_STSTR_BEHOLDX);
    }
}

void CheatsManager::notarget(Game* game, std::vector<int> args) {
    PLAYER;
    plyr->cheats ^= CF_NOTARGET;
    if (plyr->cheats & CF_NOTARGET)
        game->m_messageManager.addMessage("Notarget Mode ON");
    else
        game->m_messageManager.addMessage("Notarget Mode OFF");
}

void CheatsManager::freeze(Game* game, std::vector<int> args) {}

void CheatsManager::fly(Game* game, std::vector<int> args) {
    PLAYER;
    if (game->isRaven()) {
        // if (plyr->powers[pw_flight]) {
        //     P_PlayerEndFlight(plyr);
        //     plyr->powers[pw_flight] = 0;
        //     dsda_AddMessage("Fly mode OFF");
        // } else {
        //     P_GivePower(plyr, pw_flight);
        //     plyr->powers[pw_flight] = INT_MAX;
        //     dsda_AddMessage("Fly mode ON");
        // }
    } else {
        plyr->cheats ^= CF_FLY;
        if (plyr->cheats & CF_FLY) {
            plyr->mo->flags |= MF_NOGRAVITY;
            plyr->mo->flags |= MF_FLY;
            game->m_messageManager.addMessage("Fly mode ON");
        } else {
            plyr->mo->flags &= ~MF_NOGRAVITY;
            plyr->mo->flags &= ~MF_FLY;
            game->m_messageManager.addMessage("Fly mode OFF");
        }
    }
}

void CheatsManager::resetHealth(Game* game, std::vector<int> args) {}

void CheatsManager::tome(Game* game, std::vector<int> args) {}

void CheatsManager::chicken(Game* game, std::vector<int> args) {}

void CheatsManager::artifact(Game* game, std::vector<int> args) {}

void CheatsManager::inventory(Game* game, std::vector<int> args) {}

void CheatsManager::puzzle(Game* game, std::vector<int> args) {}

void CheatsManager::pclass(Game* game, std::vector<int> args) {}

void CheatsManager::init(Game* game, std::vector<int> args) {}

void CheatsManager::script(Game* game, std::vector<int> args) {}

}