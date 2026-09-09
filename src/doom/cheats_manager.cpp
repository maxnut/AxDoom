#include "cheats_manager.hpp"
#include "doom/defs.hpp"
#include "doom/map_types.hpp"
#include "doom/mobj.hpp"
#include "doom/game.hpp"
#include "doom/play/thinker.hpp"
#include "doom/strings.hpp"
#include "spdlog/fmt/bundled/ranges.h"
#include "wad_manager.hpp"
#include <cctype>

#define PLAYER Player* plyr = game->m_playerInfo[game->m_consolePlayer].m_player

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

void CheatsManager::responder(Key key, bool down) {
    if (down) findCheats((int)key);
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
            } else {
                // call cheat handler
                cheat.func(m_game, {cheat.arg});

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
        mt.x = plyr->x;
        mt.y = plyr->y;
        mt.angle = (plyr->angle + ANG45 / 2) * (uint64_t)45 / ANG45;
        mt.type = game->m_consolePlayer + 1;
        mt.options = 1; // arbitrary non-zero value
        game->m_playManager.spawnPlayer(mt, game->m_consolePlayer);
        plyr = game->m_playerInfo[game->m_consolePlayer].m_player;

        // reset view to center (heretic / hexen)
        plyr->lookdir = 0;

        // spawn a teleport fog
        an = plyr->angle >> ANGLETOFINESHIFT;
        game->m_playManager.spawnMobj(plyr->x + 20 * game->m_fineCosine[an],
                                      plyr->y + 20 * game->m_fineSine[an],
                                      plyr->z + TELEFOGHEIGHT,
                                      game->m_mtTfog);
        plyr->startSound(game->m_sfxRevive);
        game->m_map.mapEnd();
    }

    plyr->cheats ^= CF_GODMODE;
    if (plyr->cheats & CF_GODMODE) {
        plyr->playerHealth = game->m_godHealth; // Ty 03/09/98 - deh

        plyr->health = game->m_godHealth;
        game->m_messageManager.addMessage(s_STSTR_DQDON);
    }
    game->m_messageManager.addMessage(s_STSTR_DQDOFF);

    // if (game->isRaven())
    //     SB_Start();
}

void CheatsManager::fa(Game* game, std::vector<int> args) {
    Player* plyr = game->m_playerInfo[game->m_consolePlayer].m_player;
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
    Player* plyr = game->m_playerInfo[game->m_consolePlayer].m_player;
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
    Player* plyr = game->m_playerInfo[game->m_consolePlayer].m_player;
    plyr->cheats ^= CF_NOCLIP;
}

void CheatsManager::pw(Game* game, std::vector<int> args) {}

void CheatsManager::behold(Game* game, std::vector<int> args) {}

void CheatsManager::clev0(Game* game, std::vector<int> args) {}

void CheatsManager::clev(Game* game, std::vector<int> args) {
    if (!isdigit(args[0]) || !isdigit(args[1])) return;
    int epsd, map;

    if (WadManager::get()->getGameMode() == commercial) {
        epsd = 1; //jff was 0, but espd is 1-based
        map = (args[0] - '0') * 10 + args[1] - '0';
    } else {
        epsd = args[0] - '0';
        map = args[1] - '0';
    }
    game->loadMap(epsd, map, false);
}

void CheatsManager::mypos(Game* game, std::vector<int> args) {}

void CheatsManager::rate(Game* game, std::vector<int> args) {}

void CheatsManager::comp0(Game* game, std::vector<int> args) {}

void CheatsManager::comp(Game* game, std::vector<int> args) {}

void CheatsManager::skill0(Game* game, std::vector<int> args) {}

void CheatsManager::skill(Game* game, std::vector<int> args) {}

void CheatsManager::friction(Game* game, std::vector<int> args) {}

void CheatsManager::pushers(Game* game, std::vector<int> args) {}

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
    // doom_printf("%d Monster%s Killed", killcount, killcount == 1 ? "" : "s");
}

void CheatsManager::ddt(Game* game, std::vector<int> args) {}

void CheatsManager::revealSecret(Game* game, std::vector<int> args) {}

void CheatsManager::revealKill(Game* game, std::vector<int> args) {}

void CheatsManager::revealItem(Game* game, std::vector<int> args) {}

void CheatsManager::hom(Game* game, std::vector<int> args) {}

void CheatsManager::fast(Game* game, std::vector<int> args) {}

void CheatsManager::tntkey(Game* game, std::vector<int> args) {}

void CheatsManager::tntkeyx(Game* game, std::vector<int> args) {}

void CheatsManager::tntkeyxx(Game* game, std::vector<int> args) {}

void CheatsManager::tntweap(Game* game, std::vector<int> args) {}

void CheatsManager::tntweapx(Game* game, std::vector<int> args) {}

void CheatsManager::tntammo(Game* game, std::vector<int> args) {}

void CheatsManager::tntammox(Game* game, std::vector<int> args) {}

void CheatsManager::smart(Game* game, std::vector<int> args) {}

void CheatsManager::pitch(Game* game, std::vector<int> args) {}

void CheatsManager::megaarmour(Game* game, std::vector<int> args) {}

void CheatsManager::health(Game* game, std::vector<int> args) {}

void CheatsManager::notarget(Game* game, std::vector<int> args) {}

void CheatsManager::freeze(Game* game, std::vector<int> args) {}

void CheatsManager::fly(Game* game, std::vector<int> args) {}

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