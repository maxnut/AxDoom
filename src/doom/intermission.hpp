#pragma once

#include "doom/defs.hpp"
#include "music/music_manager.hpp"
#include "wm_types.hpp"

class GUIRenderer;

namespace doom {

//
// Different vetween registered DOOM (1994) and
//  Ultimate DOOM - Final edition (retail, 1995?).
// This is supposedly ignored for commercial
//  release (aka DOOM II), which had 34 maps
//  in one episode. So there.
constexpr int NUMEPISODES = 4;
constexpr int NUMMAPS = 9;

struct IntermissionPlayer {
    bool in = false; // whether the player is in game

    // Player stats, kills, collected items etc.
    int skills = 0;
    int sitems = 0;
    int ssecret = 0;
    int stime = 0;
    std::array<int, 4> frags{};
    int score = 0; // current score on entry, modified on return
};

struct IntermissionStart {
    int epsd = 0; // episode # (0-2)

    // if true, splash the secret level
    bool didsecret;

    // previous and next levels, origin 0
    int last = 0;
    int next = 0;
    int nextep = 0; // for when MAPINFO progression crosses into another episode.

    int maxkills = 0;
    int maxitems = 0;
    int maxsecret = 0;
    int maxfrags = 0;

    // the par time
    int partime = 0;
    int fake_partime = 0;
    bool modified_partime;

    // index of this player in game
    int pnum = 0;

    std::array<IntermissionPlayer, MAX_MAXPLAYERS> plyr{};

    // CPhipps - total game time for completed levels so far
    int totaltimes = 0;
};

enum AnimEnum {
    ANIM_ALWAYS, // determined by patch entry
    ANIM_RANDOM, // occasional
    ANIM_LEVEL // continuous
};

struct Point {
    int x = 0, y = 0;
};

struct IntermissionAnim {
    AnimEnum type;

    // period in tics between animations
    int period = 0;

    // number of animation frames
    int nanims = 0;

    // location of animation
    Point loc{};

    // ALWAYS: n/a,
    // RANDOM: period deviation (<256),
    // LEVEL: level
    int data1 = 0;

    // ALWAYS: n/a,
    // RANDOM: random base period,
    // LEVEL: n/a
    int data2 = 0;

    /* actual graphics for frames of animations
   * cphipps - const
   */
    std::array<LumpTexture, 3> p;

    // following must be initialized to zero before use!

    // next value of bcnt (used in conjunction with period)
    int nexttic = 0;

    // last drawn animation frame
    int lastdrawn = 0;

    // next frame number to animate
    int ctr = 0;

    // used by RANDOM and LEVEL when animating
    int state = 0;
};

enum IntermissionState { NoState = -1, StatCount, ShowNextLoc };

class Game;

class IntermissionScreen {
public:
    IntermissionScreen(Game* game)
        : m_game(game) {}

    void start();

    void tick();
    void draw(GUIRenderer& renderer);

private:
    void loadData();
    void initStats();
    void initAnimatedBack(bool entering);
    void initNoState();
    void initShowNextLoc();
    void checkForAccelerate();
    void updateAnimatedBack();
    void updateStats();
    void updateShowNextLoc();
    void updateNoState();
    void wait();

    int ngStatsX();
    int killPercent(int i);
    int killLimit(int i);
    int itemPercent(int i);
    int itemLimit(int i);
    int secretPercent(int i);
    int secretLimit(int i);

    void drawStats(GUIRenderer& renderer);
    void drawShowNextLoc(GUIRenderer& renderer);
    void drawNoState(GUIRenderer& renderer);
    void drawString(GUIRenderer& renderer, int cx, int cy, std::string_view sv);
    void slamBackground(GUIRenderer& renderer);
    void drawAnimatedBackground(GUIRenderer& renderer);
    void drawLF(GUIRenderer& renderer);
    void drawPercent(GUIRenderer& renderer, int x, int y, int p);
    int drawNum(GUIRenderer& renderer, int x, int y, int n, int digits);
    void drawTime(GUIRenderer& renderer, int x, int y, int t);
    void drawTimeStats(GUIRenderer& renderer, int cnt_time, int cnt_total_time, int cnt_par);
    void drawEL(GUIRenderer& renderer);
    void drawOnLNode(GUIRenderer& renderer, int n, const char* const c[]);

public:
    IntermissionStart wminfo;
    int acceleratestage = 0;
    int cnt = 0, bcnt = 0;
    const char* lf_levelname = nullptr;
    const char* lf_levelpic = nullptr;
    const char* lf_author = nullptr;
    const char* el_levelname = nullptr;
    const char* el_levelpic = nullptr;
    const char* el_author = nullptr;

private:
    IntermissionState state;

    int firstrefresh = 0;
    int sp_state = 0;
    int cnt_time = 0;
    int cnt_total_time = 0;
    int cnt_par = 0;
    int cnt_pause = 0;
    bool dofrags = false;
    bool play_early_explosion = true;
    bool snl_pointeron = false;
    bool modifiedgame = false;
    GameMode gamemode;
    std::vector<int> cnt_kills, cnt_items, cnt_secret;

    std::array<IntermissionAnim, 10> epsd0animinfo = {IntermissionAnim{ANIM_ALWAYS, TICRATE / 3, 3, {224, 104}},
                                                      {ANIM_ALWAYS, TICRATE / 3, 3, {184, 160}},
                                                      {ANIM_ALWAYS, TICRATE / 3, 3, {112, 136}},
                                                      {ANIM_ALWAYS, TICRATE / 3, 3, {72, 112}},
                                                      {ANIM_ALWAYS, TICRATE / 3, 3, {88, 96}},
                                                      {ANIM_ALWAYS, TICRATE / 3, 3, {64, 48}},
                                                      {ANIM_ALWAYS, TICRATE / 3, 3, {192, 40}},
                                                      {ANIM_ALWAYS, TICRATE / 3, 3, {136, 16}},
                                                      {ANIM_ALWAYS, TICRATE / 3, 3, {80, 16}},
                                                      {ANIM_ALWAYS, TICRATE / 3, 3, {64, 24}}};

    std::array<IntermissionAnim, 10> epsd1animinfo = {IntermissionAnim{ANIM_LEVEL, TICRATE / 3, 1, {128, 136}, 1},
                                                      {ANIM_LEVEL, TICRATE / 3, 1, {128, 136}, 2},
                                                      {ANIM_LEVEL, TICRATE / 3, 1, {128, 136}, 3},
                                                      {ANIM_LEVEL, TICRATE / 3, 1, {128, 136}, 4},
                                                      {ANIM_LEVEL, TICRATE / 3, 1, {128, 136}, 5},
                                                      {ANIM_LEVEL, TICRATE / 3, 1, {128, 136}, 6},
                                                      {ANIM_LEVEL, TICRATE / 3, 1, {128, 136}, 7},
                                                      {ANIM_LEVEL, TICRATE / 3, 3, {192, 144}, 8},
                                                      {ANIM_LEVEL, TICRATE / 3, 1, {128, 136}, 8}};

    std::array<IntermissionAnim, 10> epsd2animinfo = {IntermissionAnim{ANIM_ALWAYS, TICRATE / 3, 3, {104, 168}},
                                                      {ANIM_ALWAYS, TICRATE / 3, 3, {40, 136}},
                                                      {ANIM_ALWAYS, TICRATE / 3, 3, {160, 96}},
                                                      {ANIM_ALWAYS, TICRATE / 3, 3, {104, 80}},
                                                      {ANIM_ALWAYS, TICRATE / 3, 3, {120, 32}},
                                                      {ANIM_ALWAYS, TICRATE / 4, 3, {40, 0}}};

    int NUMANIMS[NUMEPISODES] = {sizeof(epsd0animinfo) / sizeof(IntermissionAnim),
                                 sizeof(epsd1animinfo) / sizeof(IntermissionAnim),
                                 sizeof(epsd2animinfo) / sizeof(IntermissionAnim)};

    IntermissionAnim* anims[NUMEPISODES] = {&epsd0animinfo[0], &epsd1animinfo[0], &epsd2animinfo[0]};
    std::array<LumpTexture, 10> num;
    const char* enterpic = nullptr;
    const char* exitpic = nullptr;

    Game* m_game = nullptr;
};

}