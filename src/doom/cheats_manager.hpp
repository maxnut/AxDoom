#pragma once

#include "engine/core/input.hpp"

namespace doom {

class Game;

#define CHEAT(cheat, deh_cheat, when, func, arg, repeatable)                                                           \
    CheatSequence{cheat, deh_cheat, CheatWhen(when), func, arg, repeatable}

constexpr int CHEAT_ARGS_MAX = 8; /* Maximum number of args at end of cheats */

/* killough 4/16/98: Cheat table structure */

enum CheatWhen {
    cht_always = 0,
    not_demo = 1,
    not_menu = 2,
    not_classic_demo = 4, // allowed in dsda demo format
};

enum class IDDTState {
    Disabled,
    Linedefs,
    All,
    Count
};

struct CheatSequence {
    std::string cheat;
    const char* deh_cheat;
    CheatWhen when;
    std::function<void(Game* game, std::vector<int> args)> func;
    int arg;
    int repeatable;
    uint64_t code = 0, mask = 0;

    // state used during the game
    size_t chars_read = 0;
    int param_chars_read = 0;
    char parameter_buf[CHEAT_ARGS_MAX] = "";
};

class CheatsManager {
public:
    CheatsManager(Game* game);

    void responder(Key key, bool down);
    void activateCheat(const std::string& code);
    IDDTState getIDDTState() const { return m_iddtState; }

private:
    bool findCheats(int key);
    bool cheatAllowed(CheatWhen when);

    static void mus(Game* game, std::vector<int> args);
    static void choppers(Game* game, std::vector<int> args);
    static void god(Game* game, std::vector<int> args);
    static void fa(Game* game, std::vector<int> args);
    static void k(Game* game, std::vector<int> args);
    static void kfa(Game* game, std::vector<int> args);
    static void noclip(Game* game, std::vector<int> args);
    static void pw(Game* game, std::vector<int> args);
    static void behold(Game* game, std::vector<int> args);
    static void clev0(Game* game, std::vector<int> args);
    static void clev(Game* game, std::vector<int> args);
    static void mypos(Game* game, std::vector<int> args);
    static void rate(Game* game, std::vector<int> args);
    static void comp0(Game* game, std::vector<int> args);
    static void comp(Game* game, std::vector<int> args);
    static void skill0(Game* game, std::vector<int> args);
    static void skill(Game* game, std::vector<int> args);
    static void friction(Game* game, std::vector<int> args);
    static void pushers(Game* game, std::vector<int> args);
    static void massacre(Game* game, std::vector<int> args);
    static void ddt(Game* game, std::vector<int> args);
    static void revealSecret(Game* game, std::vector<int> args);
    static void revealKill(Game* game, std::vector<int> args);
    static void revealItem(Game* game, std::vector<int> args);
    static void hom(Game* game, std::vector<int> args);
    static void fast(Game* game, std::vector<int> args);
    static void tntkey(Game* game, std::vector<int> args);
    static void tntkeyx(Game* game, std::vector<int> args);
    static void tntkeyxx(Game* game, std::vector<int> args);
    static void tntweap(Game* game, std::vector<int> args);
    static void tntweapx(Game* game, std::vector<int> args);
    static void tntammo(Game* game, std::vector<int> args);
    static void tntammox(Game* game, std::vector<int> args);
    static void smart(Game* game, std::vector<int> args);
    static void pitch(Game* game, std::vector<int> args);
    static void megaarmour(Game* game, std::vector<int> args);
    static void health(Game* game, std::vector<int> args);
    static void notarget(Game* game, std::vector<int> args);
    static void freeze(Game* game, std::vector<int> args);
    static void fly(Game* game, std::vector<int> args);

    // heretic
    static void resetHealth(Game* game, std::vector<int> args);
    static void tome(Game* game, std::vector<int> args);
    static void chicken(Game* game, std::vector<int> args);
    static void artifact(Game* game, std::vector<int> args);

    // hexen
    static void inventory(Game* game, std::vector<int> args);
    static void puzzle(Game* game, std::vector<int> args);
    static void pclass(Game* game, std::vector<int> args);
    static void init(Game* game, std::vector<int> args);
    static void script(Game* game, std::vector<int> args);

public:
    std::vector<CheatSequence> m_cheats;

private:
    IDDTState m_iddtState = IDDTState::Disabled;
    Game* m_game = nullptr;
};

}