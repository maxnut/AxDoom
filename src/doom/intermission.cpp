#include "doom/intermission.hpp"
#include "doom/defs.hpp"
#include "doom/game.hpp"
#include "font.hpp"
#include "gui_renderer.hpp"
#include "wad_manager.hpp"

namespace doom {

//
// Data needed to add patches to full screen intermission pics.
// Patches are statistics messages, and animations.
// Loads of by-pixel layout and placement, offsets etc.
//

// Not used
// in tics
//U constexpr int PAUSELEN =    (TICRATE*2);
//U constexpr int SCORESTEP =    100;
//U constexpr int ANIMPERIOD =    32;
// pixel distance from "(YOU)" to "PLAYER N"
//U constexpr int STARDIST =  10;
//U constexpr int WK = 1;

// GLOBAL LOCATIONS
constexpr int WI_TITLEY = 2;
constexpr int WI_SPACINGY = 33;

// SINGLE-PLAYER STUFF
constexpr int SP_STATSX = 50;
constexpr int SP_STATSY = 50;

constexpr int SP_TIMEX = 8;
// proff/nicolas 09/20/98 -- changed for hi-res
constexpr int SP_TIMEY = 160;
//constexpr int SP_TIMEY =      (SCREENHEIGHT-32);

// NET GAME STUFF
constexpr int NG_STATSY = 50;

constexpr int NG_SPACINGX = 64;

// Used to display the frags matrix at endgame
// DEATHMATCH STUFF
constexpr int DM_MATRIXX = 42;
constexpr int DM_MATRIXY = 68;

constexpr int DM_SPACINGX = 40;

constexpr int DM_TOTALSX = 269;

constexpr int DM_KILLERSX = 10;
constexpr int DM_KILLERSY = 100;
constexpr int DM_VICTIMSX = 5;
constexpr int DM_VICTIMSY = 50;

//
// Locally used stuff.
//
constexpr int FB = 0;

// States for single-player
constexpr int SP_KILLS = 0;
constexpr int SP_ITEMS = 2;
constexpr int SP_SECRET = 4;
constexpr int SP_FRAGS = 6;
constexpr int SP_TIME = 8;

constexpr int SP_PAUSE = 1;

// in seconds
constexpr int SHOWNEXTLOCDELAY = 4;

// You Are Here graphic
static const char* yah[3] = {"WIURH0", "WIURH1", 0};

// splat
static const char* splat[2] = {"WISPLAT", 0};

// %, : graphics
static const char percent[] = {"WIPCNT"};
static const char colon[] = {"WICOLON"};

// minus sign
static const char wiminus[] = {"WIMINUS"};

// "Finished!" graphics
static const char finished[] = {"WIF"};

// "Entering" graphic
static const char entering[] = {"WIENTER"};

// "secret"
static const char sp_secret[] = {"WISCRT2"};

// "Kills", "Scrt", "Items", "Frags"
static const char kills[] = {"WIOSTK"};
static const char secret[] = {"WIOSTS"};
static const char items[] = {"WIOSTI"};
static const char frags[] = {"WIFRGS"};

// Time sucks.
static const char time1[] = {"WITIME"};
static const char par[] = {"WIPAR"};
static const char sucks[] = {"WISUCKS"};

// "killers", "victims"
static const char killers[] = {"WIKILRS"};
static const char victims[] = {"WIVCTMS"};

// "Total", your face, your dead face
static const char total[] = {"WIMSTT"};
static const char star[] = {"STFST01"};
static const char bstar[] = {"STFDEAD0"};

// "red P[1..g_maxplayers]"
static const char facebackp[] = {"STPB0"};

static Point lnodes[NUMEPISODES][NUMMAPS] = {// Episode 0 World Map
                                             {
                                                 {185, 164}, // location of level 0 (CJ)
                                                 {148, 143}, // location of level 1 (CJ)
                                                 {69, 122}, // location of level 2 (CJ)
                                                 {209, 102}, // location of level 3 (CJ)
                                                 {116, 89}, // location of level 4 (CJ)
                                                 {166, 55}, // location of level 5 (CJ)
                                                 {71, 56}, // location of level 6 (CJ)
                                                 {135, 29}, // location of level 7 (CJ)
                                                 {71, 24} // location of level 8 (CJ)
                                             },

                                             // Episode 1 World Map should go here
                                             {
                                                 {254, 25}, // location of level 0 (CJ)
                                                 {97, 50}, // location of level 1 (CJ)
                                                 {188, 64}, // location of level 2 (CJ)
                                                 {128, 78}, // location of level 3 (CJ)
                                                 {214, 92}, // location of level 4 (CJ)
                                                 {133, 130}, // location of level 5 (CJ)
                                                 {208, 136}, // location of level 6 (CJ)
                                                 {148, 140}, // location of level 7 (CJ)
                                                 {235, 158} // location of level 8 (CJ)
                                             },

                                             // Episode 2 World Map should go here
                                             {
                                                 {156, 168}, // location of level 0 (CJ)
                                                 {48, 154}, // location of level 1 (CJ)
                                                 {174, 95}, // location of level 2 (CJ)
                                                 {265, 75}, // location of level 3 (CJ)
                                                 {130, 48}, // location of level 4 (CJ)
                                                 {279, 23}, // location of level 5 (CJ)
                                                 {198, 48}, // location of level 6 (CJ)
                                                 {140, 25}, // location of level 7 (CJ)
                                                 {281, 136} // location of level 8 (CJ)
                                             }};

int IntermissionScreen::ngStatsX() {
    return 32 + WadManager::get()->getPatchTexture(star).m_patch->m_width / 2 + 32 * !dofrags;
}

void IntermissionScreen::start() {
    acceleratestage = 0;
    cnt = bcnt = 0;
    firstrefresh = 1;
    gamemode = WadManager::get()->getGameMode();

    if (gamemode != retail)
        if (wminfo.epsd > 2) wminfo.epsd -= 3;

    loadData();

    enterpic = m_game->m_mapInfoManager.getEnterPic();
    exitpic = m_game->m_mapInfoManager.getExitPic();

    // TODO
    // if (deathmatch)
    //     WI_initDeathmatchStats();
    // else if (netgame)
    //     WI_initNetgameStats();
    // else
    initStats();

    for (auto* wad : WadManager::get()->getWadList()) {
        if (wad->getHeader().m_identification == "PWAD") {
            modifiedgame = true;
            break;
        }
    }
}

void IntermissionScreen::loadData() {
    char name[9]; // limited to 8 characters
    IntermissionAnim* a = nullptr;

    if (gamemode != commercial) {
        if (wminfo.epsd < 3) {
            for (int j = 0; j < NUMANIMS[wminfo.epsd]; j++) {
                a = &anims[wminfo.epsd][j];
                for (int i = 0; i < a->nanims; i++) {
                    // MONDO HACK!
                    if (wminfo.epsd != 1 || j != 8) {
                        // animations
                        snprintf(name, sizeof(name), "WIA%d%.2d%.2d", wminfo.epsd, j, i);
                        a->p[i] = WadManager::get()->getPatchTexture(name);
                    } else {
                        // HACK ALERT!
                        if (m_game->m_map.m_mapNum == 8)
                            a->p[i] = anims[1][6].p[i]; // if map is E2M8, use E2M7 data
                        else
                            a->p[i] = anims[1][4].p[i]; // E2M5 data (for E2M9)
                    }
                }
            }
        }
    }

    for (int i = 0; i < 10; i++) {
        // numbers 0-9
        snprintf(name, sizeof(name), "WINUM%d", i);
        num[i] = WadManager::get()->getPatchTexture(name);
    }
}

void IntermissionScreen::initStats() {
    state = StatCount;
    acceleratestage = 0;
    sp_state = 1;

    cnt_kills.clear();
    cnt_items.clear();
    cnt_secret.clear();
    cnt_kills.push_back(-1);
    cnt_items.push_back(-1);
    cnt_secret.push_back(-1);
    cnt_time = cnt_par = cnt_total_time = -1;
    cnt_pause = TICRATE;

    initAnimatedBack(false);
}

void IntermissionScreen::initAnimatedBack(bool entering) {
    if (exitpic) return;
    if (enterpic && entering) return;

    if (gamemode == commercial) // no animation for DOOM2
        return;

    if (wminfo.epsd < 0 || wminfo.epsd > 2) return;

    for (size_t i = 0; i < NUMANIMS[wminfo.epsd]; i++) {
        IntermissionAnim& a = anims[wminfo.epsd][i];

        // init variables
        // [crispy] Do not reset animation timers upon switching to "Entering" state
        // via WI_initShowNextLoc. Fixes notable blinking of Tower of Babel drawing
        // and the rest of animations from being restarted.
        if (!entering) a.ctr = -1;

        // specify the next time to draw it
        if (a.type == ANIM_ALWAYS)
            a.nexttic = bcnt + 1 + (m_game->m_rng.mrandom() % a.period);
        else if (a.type == ANIM_RANDOM)
            a.nexttic = bcnt + 1 + a.data2 + (m_game->m_rng.mrandom() % a.data1);
        else if (a.type == ANIM_LEVEL)
            a.nexttic = bcnt + 1;
    }
}

void IntermissionScreen::tick() {
    // counter for general background animation
    bcnt++;

    if (bcnt == 1) {
        // int mnum;
        // int muslump;

        // dsda_IntermissionMusic(&mnum, &muslump);

        // if (muslump >= 0) {
        //     S_ChangeMusInfoMusic(muslump, true);
        // } else {
        //     S_ChangeMusic(mnum, true);
        // }
        m_game->playSong(gamemode == commercial ? mus_dm2int : mus_inter);
    }

    checkForAccelerate();

    switch (state) {
    case StatCount:
        // if (deathmatch)
        //     WI_updateDeathmatchStats();
        // else if (netgame)
        //     WI_updateNetgameStats();
        // else
        updateStats();
        break;

    case ShowNextLoc:
        updateShowNextLoc();
        break;

    case NoState:
        updateNoState();
        break;
    }
}

void IntermissionScreen::checkForAccelerate() {
    // check for button presses to skip delays
    for (size_t i = 0; i < m_game->m_maxPlayers; i++) {
        if (!m_game->m_playerInfo[i].m_inGame) continue;
        Player& player = m_game->m_players[i];
        if (player.cmd.buttons & BT_ATTACK) {
            if (!player.attackdown) acceleratestage = 1;
            player.attackdown = true;
        } else
            player.attackdown = false;

        if (player.cmd.buttons & BT_USE) {
            if (!player.usedown) acceleratestage = 1;
            player.usedown = true;
        } else
            player.usedown = false;
    }
}

void IntermissionScreen::updateAnimatedBack() {
    if (exitpic) return;
    if (enterpic && state != StatCount) return;

    if (gamemode == commercial) return;

    if (wminfo.epsd < 0 || wminfo.epsd > 2) return;

    for (size_t i = 0; i < NUMANIMS[wminfo.epsd]; i++) {
        auto& a = anims[wminfo.epsd][i];

        if (bcnt == a.nexttic) {
            switch (a.type) {
            case ANIM_ALWAYS:
                if (++a.ctr >= a.nanims) a.ctr = 0;
                a.nexttic = bcnt + a.period;
                break;

            case ANIM_RANDOM:
                a.ctr++;
                if (a.ctr == a.nanims) {
                    a.ctr = -1;
                    a.nexttic = bcnt + a.data2 + (m_game->m_rng.mrandom() % a.data1);
                } else
                    a.nexttic = bcnt + a.period;
                break;

            case ANIM_LEVEL:
                // gawd-awful hack for level anims
                if (!(state == StatCount && i == 7) && wminfo.next == a.data1) {
                    a.ctr++;
                    if (a.ctr == a.nanims) a.ctr--;
                    a.nexttic = bcnt + a.period;
                }
                break;
            }
        }
    }
}

void IntermissionScreen::updateStats() {
    updateAnimatedBack();

    const int me = wminfo.pnum;

    if (acceleratestage && sp_state != 10) {
        acceleratestage = 0;
        cnt_kills[0] = killPercent(me);
        cnt_items[0] = itemPercent(me);
        cnt_secret[0] = secretPercent(me);

        cnt_total_time = wminfo.totaltimes / TICRATE;
        cnt_time = wminfo.plyr[me].stime / TICRATE;
        cnt_par = wminfo.partime / TICRATE;
        m_game->startVoidSound(sfx_barexp);
        sp_state = 10;
    }

    if (sp_state == 2) {
        cnt_kills[0] += 2;

        if (!(bcnt & 3)) m_game->startVoidSound(sfx_pistol);

        if (cnt_kills[0] >= killLimit(me)) {
            cnt_kills[0] = killPercent(me);
            m_game->startVoidSound(sfx_barexp);
            sp_state++;
        }
    } else if (sp_state == 4) {
        cnt_items[0] += 2;

        if (!(bcnt & 3)) m_game->startVoidSound(sfx_pistol);

        if (cnt_items[0] >= itemLimit(me)) {
            cnt_items[0] = itemPercent(me);
            m_game->startVoidSound(sfx_barexp);
            sp_state++;
        }
    } else if (sp_state == 6) {
        cnt_secret[0] += 2;

        if (!(bcnt & 3)) m_game->startVoidSound(sfx_pistol);

        if (cnt_secret[0] >= secretLimit(me)) {
            cnt_secret[0] = secretPercent(me);
            m_game->startVoidSound(sfx_barexp);
            sp_state++;
        }
    } else if (sp_state == 8) {
        if (!(bcnt & 3) && play_early_explosion) //e6y: do not play count sound after explosion sound
            m_game->startVoidSound(sfx_pistol);

        cnt_time += 3;

        if (cnt_time >= wminfo.plyr[me].stime / TICRATE) cnt_time = wminfo.plyr[me].stime / TICRATE;

        cnt_total_time += 3;

        if (cnt_total_time >= wminfo.totaltimes / TICRATE) cnt_total_time = wminfo.totaltimes / TICRATE;

        cnt_par += 3;

        // e6y
        // if par time is hidden (if modifiedgame is true)
        // the game should play explosion sound immediately after
        // the counter will reach level time instead of par time
        if (modifiedgame && play_early_explosion) {
            if ((cnt_time >= wminfo.plyr[me].stime / TICRATE) &&
                (m_game->m_compLevel < lxdoom_1_compatibility || cnt_total_time >= wminfo.totaltimes / TICRATE)) {
                // for ExM8 levels if the player won't have pressed <Use>
                if (m_game->m_compLevel < lxdoom_1_compatibility) cnt_total_time = wminfo.totaltimes / TICRATE;

                m_game->startVoidSound(sfx_barexp);
                play_early_explosion = false; // do not play it twice or more
            }
        }

        if (cnt_par >= wminfo.partime / TICRATE) {
            cnt_par = wminfo.partime / TICRATE;

            if ((cnt_time >= wminfo.plyr[me].stime / TICRATE) &&
                (m_game->m_compLevel < lxdoom_1_compatibility || cnt_total_time >= wminfo.totaltimes / TICRATE)) {
                //e6y: for ExM8 levels
                if (m_game->m_compLevel < lxdoom_1_compatibility) cnt_total_time = wminfo.totaltimes / TICRATE;

                if (!modifiedgame) //e6y: do not play explosion sound if it was already played
                    m_game->startVoidSound(sfx_barexp);
                sp_state++;
            }
        }
    } else if (sp_state == 10) {
        if (acceleratestage) {
            m_game->startVoidSound(sfx_sgcock);

            if (gamemode == commercial)
                initNoState();
            else
                initShowNextLoc();
        }
    } else if (sp_state & 1) {
        play_early_explosion = true; //e6y
        if (!--cnt_pause) {
            sp_state++;
            cnt_pause = TICRATE;
        }
    }
}

int IntermissionScreen::killPercent(int i) {
    return wminfo.maxkills ? (wminfo.plyr[i].skills * 100) / wminfo.maxkills : std::max(1, wminfo.plyr[i].skills) * 100;
}

int IntermissionScreen::killLimit(int i) {
    return wminfo.maxkills ? (wminfo.plyr[i].skills * 100) / wminfo.maxkills : (wminfo.plyr[i].skills * 100);
}

int IntermissionScreen::itemPercent(int i) {
    return wminfo.maxitems ? (wminfo.plyr[i].sitems * 100) / wminfo.maxitems : 100;
}

int IntermissionScreen::itemLimit(int i) {
    return wminfo.maxitems ? (wminfo.plyr[i].sitems * 100) / wminfo.maxitems : (wminfo.plyr[i].sitems * 100);
}

int IntermissionScreen::secretPercent(int i) {
    return wminfo.maxsecret ? (wminfo.plyr[i].ssecret * 100) / wminfo.maxsecret : 100;
}

int IntermissionScreen::secretLimit(int i) {
    return wminfo.maxsecret                            ? (wminfo.plyr[i].ssecret * 100) / wminfo.maxsecret
        : m_game->m_compLevel < lxdoom_1_compatibility ? 0
                                                       : 100;
}

void IntermissionScreen::wait() {
    bool showCast = m_game->m_map.m_mapNum == 30 ||
        (WadManager::get()->getMission() == Mission::pack_nerve && m_game->allowIncompatibility() &&
         m_game->m_map.m_mapNum == 8) ||
        (m_game->finaleShortcut());

    if ((m_game->allowIncompatibility() && gamemode == commercial && !m_game->m_netGame) && !showCast)
        cnt = TICRATE + 10;
    else
        cnt = 10;
}

void IntermissionScreen::initNoState() {
    state = NoState;
    acceleratestage = 0;
    wait();
}

void IntermissionScreen::initShowNextLoc() {
    int behaviour = m_game->m_mapInfoManager.showNextLocBehaviour();

    if (behaviour & WI_SHOW_NEXT_DONE) {
        m_game->worldDone();
        return;
    }

    if (behaviour & WI_SHOW_NEXT_LOC) {
        state = ShowNextLoc;
    }

    if (behaviour & WI_SHOW_NEXT_EPISODAL) {
        // episode change possible
        if (wminfo.epsd != wminfo.nextep) {
            wminfo.epsd = wminfo.nextep;
            wminfo.last = wminfo.next - 1;
            loadData();
        }
    }

    acceleratestage = 0;

    // e6y: That was pretty easy - only a HEX editor and luck
    // There is no more desync on ddt-tas.zip\e4tux231.lmp
    // --------- tasdoom.idb ---------
    // .text:00031194 loc_31194:      ; CODE XREF: WI_updateStats+3A9j
    // .text:00031194                 mov     ds:state, 1
    // .text:0003119E                 mov     ds:acceleratestage, 0
    // .text:000311A8                 mov     ds:cnt, 3Ch
    // nowhere no hide
    if (m_game->m_compLevel == tasdoom_compatibility)
        cnt = 60;
    else
        cnt = SHOWNEXTLOCDELAY * TICRATE;

    initAnimatedBack(true);
}

void IntermissionScreen::updateShowNextLoc() {
    updateAnimatedBack();

    if (!--cnt || acceleratestage)
        initNoState();
    else
        snl_pointeron = (cnt & 31) < 20;
}

void IntermissionScreen::updateNoState() {
    updateAnimatedBack();

    if (!--cnt ||
        ((m_game->allowIncompatibility() && gamemode == commercial && !m_game->m_netGame) && acceleratestage)) {
        m_game->worldDone();
    }
}

void IntermissionScreen::draw(GUIRenderer& renderer) {
    switch (state) {
    case StatCount:
        // if (deathmatch)
        //     WI_drawDeathmatchStats();
        // else if (netgame)
        //     WI_drawNetgameStats();
        // else
        drawStats(renderer);
        break;

    case ShowNextLoc:
        drawShowNextLoc(renderer);
        break;

    case NoState:
        drawNoState(renderer);
        break;
    }
}

void IntermissionScreen::slamBackground(GUIRenderer& renderer) {
    char name[9]; // limited to 8 characters

    if (state != StatCount && enterpic)
        strcpy(name, enterpic);
    else if (exitpic)
        strcpy(name, exitpic);
    else if (gamemode == commercial || wminfo.epsd < 0 || (gamemode == retail && wminfo.epsd >= 3))
        strcpy(name, "INTERPIC");
    else
        snprintf(name, sizeof(name), "WIMAP%d", wminfo.epsd);

    // e6y: wide-res
    renderer.clearBorder();

    // background
    renderer.drawTexture(0, 0, name, true, VPT_STRETCH);
}

void IntermissionScreen::drawAnimatedBackground(GUIRenderer& renderer) {
    if (exitpic) return;
    if (enterpic && state != StatCount) return;

    if (gamemode == commercial) //jff 4/25/98 Someone forgot commercial an enum
        return;

    if (wminfo.epsd < 0 || wminfo.epsd > 2) return;

    IntermissionAnim* a = nullptr;

    // [crispy] show Fortress of Mystery if it has been completed
    if (wminfo.epsd == 1 && wminfo.didsecret) {
        a = &anims[1][7];

        renderer.drawTexture(a->loc.x, a->loc.y, a->p[2], false, VPT_STRETCH);
    }

    for (size_t i = 0; i < NUMANIMS[wminfo.epsd]; i++) {
        a = &anims[wminfo.epsd][i];

        if (a->ctr >= 0)
            // CPhipps - patch drawing updated
            renderer.drawTexture(a->loc.x, a->loc.y, a->p[a->ctr], false, VPT_STRETCH);
    }
}

static void levelNameLump(int epis, int map, char* buf) {
    if (WadManager::get()->getGameMode() == commercial) {
        snprintf(buf, 9, "CWILV%2.2d", map);
    } else {
        snprintf(buf, 9, "WILV%d%d", epis, map);
    }
}

void IntermissionScreen::drawLF(GUIRenderer& renderer) {
    int y = WI_TITLEY;
    char lname[9];

    m_game->m_mapInfoManager.prepareFinished();

    auto& font = Font::getHudFont();

    if (lf_levelname) {
        // The level defines a new name but no texture for the name.
        drawString(renderer, 160, y, lf_levelname);

        y += (5 * font.m_height / 4);
    } else {
        // draw <LevelName>
        /* cph - get the graphic lump name and use it */
        if (lf_levelpic)
            strcpy(lname, lf_levelpic);
        else
            levelNameLump(wminfo.epsd, wminfo.last, lname);

        if (!WadManager::get()->lumpExists(lname)) return;

        // CPhipps - patch drawing updated
        auto tex = WadManager::get()->getPatchTexture(lname);
        renderer.drawTexture((320 - tex.m_patch->m_width) / 2.f, y, tex, true, VPT_STRETCH);

        y += (5 * tex.m_patch->m_height) / 4;
    }

    if (lf_author) {
        drawString(renderer, 160, y, lf_author);

        y += (5 * font.m_height / 4);
    }

    // CPhipps - patch drawing updated
    // draw "Finished!"
    auto tex = WadManager::get()->getPatchTexture(finished);
    renderer.drawTexture((320 - tex.m_patch->m_width) / 2.f, y, tex, false, VPT_STRETCH);
}

void IntermissionScreen::drawString(GUIRenderer& renderer, int cx, int cy, std::string_view sv) {
    constexpr int SPACEWIDTH = 4;
    auto& font = Font::getHudFont();

    int width = 0;

    // center the text.
    for (char c : sv) {
        c = toupper(c) - HU_FONTSTART;
        if (c < 0 || c > HU_FONTSIZE) {
            width += SPACEWIDTH; // space
            continue;
        }
        width += font.m_textures[c].m_patch->m_width;
    }
    cx -= width / 2;
    if (cx < 0) cx = 0;

    for (char c : sv) {
        c = toupper(c) - HU_FONTSTART;
        if (c < 0 || c > HU_FONTSIZE) {
            cx += SPACEWIDTH; // space
            continue;
        }
        int w = font.m_textures[c].m_patch->m_width;
        if (cx + w > 320) break;

        renderer.drawTexture(cx, cy, font.m_textures[c], false, PatchTranslation(VPT_STRETCH | VPT_TRANS));
        cx += w;
    }
}

int IntermissionScreen::drawNum(GUIRenderer& renderer, int x, int y, int n, int digits) {
    int fontwidth = num[0].m_patch->m_width;
    int neg;
    int temp;

    if (digits < 0) {
        if (!n) {
            // make variable-length zeros 1 digit long
            digits = 1;
        } else {
            // figure out # of digits in #
            digits = 0;
            temp = n;

            while (temp) {
                temp /= 10;
                digits++;
            }
        }
    }

    neg = n < 0;
    if (neg) n = -n;

    // if non-number, do not draw it
    if (n == 1994) return 0;

    // draw the new number
    while (digits--) {
        x -= fontwidth;
        // CPhipps - patch drawing updated
        renderer.drawTexture(x, y, num[n % 10], false, VPT_STRETCH);
        n /= 10;
    }

    // draw a minus sign if necessary
    if (neg)
        // CPhipps - patch drawing updated
        renderer.drawTexture(x -= 8, y, wiminus, false, VPT_STRETCH);

    return x;
}

void IntermissionScreen::drawPercent(GUIRenderer& renderer, int x, int y, int p) {
    if (p < 0) return;

    renderer.drawTexture(x, y, percent, false, VPT_STRETCH);
    drawNum(renderer, x, y, p, -1);
}

void IntermissionScreen::drawTime(GUIRenderer& renderer, int x, int y, int t) {
    if (t < 0) return;

    auto colonTex = WadManager::get()->getPatchTexture(colon);
    auto sucksTex = WadManager::get()->getPatchTexture(sucks);

    if (t < 100 * 60 * 60)
        for (;;) {
            int n = t % 60;
            t /= 60;
            x = drawNum(renderer, x, y, n, (t || n > 9) ? 2 : 1) - colonTex.m_patch->m_width;

            // draw
            if (t)
                // CPhipps - patch drawing updated
                renderer.drawTexture(x, y, colonTex, false, VPT_STRETCH);
            else
                break;
        }
    else
        renderer.drawTexture(x - sucksTex.m_patch->m_width, y, sucksTex, false, VPT_STRETCH);
}

void IntermissionScreen::drawTimeStats(GUIRenderer& renderer, int cnt_time, int cnt_total_time, int cnt_par) {
    renderer.drawTexture(SP_TIMEX, SP_TIMEY, time1, false, VPT_STRETCH);
    drawTime(renderer, 320 / 2 - SP_TIMEX, SP_TIMEY, cnt_time);

    renderer.drawTexture(SP_TIMEX, (SP_TIMEY + 200) / 2.f, total, false, VPT_STRETCH);
    drawTime(renderer, 320 / 2 - SP_TIMEX, (SP_TIMEY + 200) / 2, cnt_total_time);

    // Ty 04/11/98: redid logic: should skip only if with pwad but
    // without deh patch
    // killough 2/22/98: skip drawing par times on pwads
    // Ty 03/17/98: unless pars changed with deh patch

    if (!(modifiedgame && !wminfo.modified_partime) ||
        (WadManager::get()->getMission() == Mission::pack_nerve && m_game->allowIncompatibility())) {
        if (wminfo.epsd < 4 || wminfo.modified_partime) {
            int display_count;

            display_count = wminfo.fake_partime && cnt_par >= 0 ? wminfo.fake_partime / TICRATE : cnt_par;

            renderer.drawTexture(320 / 2.f + SP_TIMEX, SP_TIMEY, par, false, VPT_STRETCH);
            drawTime(renderer, 320 - SP_TIMEX, SP_TIMEY, display_count);
        }
    }
}

void IntermissionScreen::drawStats(GUIRenderer& renderer) {
    int lh = (3 * num[0].m_patch->m_height) / 2;

    slamBackground(renderer);

    // draw animated background
    drawAnimatedBackground(renderer);

    drawLF(renderer);

    renderer.drawTexture(SP_STATSX, SP_STATSY, kills, false, VPT_STRETCH);
    if (!cnt_kills.empty()) drawPercent(renderer, 320 - SP_STATSX, SP_STATSY, cnt_kills[0]);

    renderer.drawTexture(SP_STATSX, SP_STATSY + lh, items, false, VPT_STRETCH);
    if (!cnt_items.empty()) drawPercent(renderer, 320 - SP_STATSX, SP_STATSY + lh, cnt_items[0]);

    renderer.drawTexture(SP_STATSX, SP_STATSY + 2 * lh, sp_secret, false, VPT_STRETCH);
    if (!cnt_secret.empty()) drawPercent(renderer, 320 - SP_STATSX, SP_STATSY + 2 * lh, cnt_secret[0]);

    drawTimeStats(renderer, cnt_time, cnt_total_time, cnt_par);
}

void IntermissionScreen::drawEL(GUIRenderer& renderer) {
    int y = WI_TITLEY;
    char lname[9];

    auto enteringTex = WadManager::get()->getPatchTexture(entering);

    // draw "Entering"
    // CPhipps - patch drawing updated
    renderer.drawTexture((320 - enteringTex.m_patch->m_width) / 2.f, y, entering, false, VPT_STRETCH);

    y += (5 * enteringTex.m_patch->m_height) / 4;

    m_game->m_mapInfoManager.prepareEntering();

    if (el_levelname) {
        // The level defines a new name but no texture for the name.
        drawString(renderer, 160, y, el_levelname);

        y += (5 * Font::getHudFont().m_height / 4);
    } else {
        /* cph - get the graphic lump name */
        if (el_levelpic)
            strcpy(lname, el_levelpic);
        else
            levelNameLump(wminfo.nextep, wminfo.next, lname);

        if (!WadManager::get()->lumpExists(lname)) return;

        auto tex = WadManager::get()->getPatchTexture(lname);

        // fullscreen cwilv graphic
        if (tex.m_patch->m_height == 200) y = WI_TITLEY;

        // CPhipps - patch drawing updated
        // draw level
        renderer.drawTexture((320 - tex.m_patch->m_width) / 2.f, y, lname, true, VPT_STRETCH);

        y += (5 * tex.m_patch->m_height) / 4;
    }

    if (el_author) {
        drawString(renderer, 160, y, el_author);

        y += (5 * Font::getHudFont().m_height / 4);
    }
}

void IntermissionScreen::drawOnLNode(GUIRenderer& renderer, int n, const char* const c[]) {
    int i;
    bool fits = false;

    i = 0;
    do {
        int left;
        int top;
        int right;
        int bottom;
        const LumpTexture tex = WadManager::get()->getPatchTexture(c[i]);
        const wad::Patch* patch = tex.m_patch;

        left = lnodes[wminfo.epsd][n].x - patch->m_leftOffset;
        top = lnodes[wminfo.epsd][n].y - patch->m_topOffset;
        right = left + patch->m_width;
        bottom = top + patch->m_height;

        if (left >= 0 && right < 320 && top >= 0 && bottom < 200) {
            fits = true;
        } else {
            i++;
        }
    } while (!fits && i != 2 && c[i]);

    if (fits && i < 2) {
        // CPhipps - patch drawing updated
        renderer.drawTexture(lnodes[wminfo.epsd][n].x, lnodes[wminfo.epsd][n].y, c[i], false, VPT_STRETCH);
    } else {
        // DEBUG
        //jff 8/3/98 use logical output routine
        spdlog::debug("Could not place patch on level {}", n + 1);
    }
}

void IntermissionScreen::drawShowNextLoc(GUIRenderer& renderer) {
    if (m_game->m_mapInfoManager.skipDrawShowNextLoc()) {
        return;
    }

    slamBackground(renderer);

    // draw animated background
    drawAnimatedBackground(renderer);

    // custom interpic.
    if (exitpic || (enterpic && state != StatCount)) {
        drawEL(renderer);
        return;
    }

    if (gamemode != commercial) {
        if (wminfo.epsd < 0 || wminfo.epsd > 2) {
            drawEL(renderer); // "Entering..." if not E1 or E2
            return;
        }

        int last = (wminfo.last == 8) ? wminfo.next - 1 : wminfo.last;

        // draw a splat on taken cities.
        for (int i = 0; i <= last; i++) drawOnLNode(renderer, i, splat);

        // splat the secret level?
        if (wminfo.didsecret) drawOnLNode(renderer, 8, splat);

        // draw flashing ptr
        if (snl_pointeron) drawOnLNode(renderer, wminfo.next, yah);
    }

    if (WadManager::get()->getMission() == Mission::pack_nerve && m_game->allowIncompatibility() && wminfo.last == 7)
        return; // MAP08 end game

    // draws which level you are entering..
    if ((gamemode != commercial) || (m_game->m_map.m_mapNum != 30)) // allows for MAP31 entering screen, if not MAP30
        drawEL(renderer);
}

void IntermissionScreen::drawNoState(GUIRenderer& renderer) {
    snl_pointeron = true;
    drawShowNextLoc(renderer);
}

}