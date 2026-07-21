#include "finale.hpp"
#include "app.hpp"
#include "color_range.hpp"
#include "doom/defs.hpp"
#include "doom/strings.hpp"
#include "font.hpp"
#include "stretch.hpp"
#include "utils.hpp"
#include "wad_manager.hpp"
#include "doom/game.hpp"
#include "gui_renderer.hpp"
#include "wm_types.hpp"

namespace doom {

// defines for the end mission display text                     // phares

constexpr float TEXTSPEED = 3; // original value                    // phares
constexpr float TEXTWAIT = 250; // original value                    // phares
constexpr float NEWTEXTSPEED = 0.01f; // new value                         // phares
constexpr float NEWTEXTWAIT = 1000; // new value                         // phares

static const std::array<CastInfo, 17> castorder_d2 = {
    CastInfo{&s_CC_ZOMBIE, MT_POSSESSED},
    {&s_CC_SHOTGUN, MT_SHOTGUY},
    {&s_CC_HEAVY, MT_CHAINGUY},
    {&s_CC_IMP, MT_TROOP},
    {&s_CC_DEMON, MT_SERGEANT},
    {&s_CC_LOST, MT_SKULL},
    {&s_CC_CACO, MT_HEAD},
    {&s_CC_HELL, MT_KNIGHT},
    {&s_CC_BARON, MT_BRUISER},
    {&s_CC_ARACH, MT_BABY},
    {&s_CC_PAIN, MT_PAIN},
    {&s_CC_REVEN, MT_UNDEAD},
    {&s_CC_MANCU, MT_FATSO},
    {&s_CC_ARCH, MT_VILE},
    {&s_CC_SPIDER, MT_SPIDER},
    {&s_CC_CYBER, MT_CYBORG},
    {&s_CC_HERO, MT_PLAYER},
};

static const std::array<CastInfo, 10> castorder_d1 = {
    CastInfo{&s_CC_ZOMBIE, MT_POSSESSED},
    {&s_CC_SHOTGUN, MT_SHOTGUY},
    {&s_CC_IMP, MT_TROOP},
    {&s_CC_DEMON, MT_SERGEANT},
    {&s_CC_LOST, MT_SKULL},
    {&s_CC_CACO, MT_HEAD},
    {&s_CC_BARON, MT_BRUISER},
    {&s_CC_SPIDER, MT_SPIDER},
    {&s_CC_CYBER, MT_CYBORG},
    {&s_CC_HERO, MT_PLAYER},
};

static const char* pfub1 = "PFUB1";
static const char* pfub2 = "PFUB2";

FinaleScreen::FinaleScreen(Game* game)
    : m_game(game) {
    castorder = castorder_d2.data();
}

void FinaleScreen::start() {
    GameMode gamemode = WadManager::get()->getGameMode();
    Mission gamemission = WadManager::get()->getMission();
    int gamemap = m_game->m_map.m_mapNum;
    int gameepisode = m_game->m_map.m_episode;
    // Okay - IWAD dependend stuff.
    // This has been changed severly, and
    //  some stuff might have changed in the process.
    switch (gamemode) {
    // DOOM 1 - E1, E3 or E4, but each nine missions
    case shareware:
    case registered:
    case retail: {
        switch (gameepisode) {
        case 1:
            finaleflat = bgflatE1; // Ty 03/30/98 - new externalized bg flats
            finaletext = s_E1TEXT; // Ty 03/23/98 - Was e1text variable.
            break;
        case 2:
            finaleflat = bgflatE2;
            finaletext = s_E2TEXT; // Ty 03/23/98 - Same stuff for each
            break;
        case 3:
            finaleflat = bgflatE3;
            finaletext = s_E3TEXT;
            break;
        case 4:
            finaleflat = bgflatE4;
            finaletext = s_E4TEXT;
            break;
        default:
            // Ouch.
            break;
        }
        break;
    }

    // DOOM II and missions packs with E1, M34
    case commercial: {
        // Ty 08/27/98 - added the gamemission logic
        switch (gamemap) {
        case 6:
            finaleflat = bgflat06;
            finaletext = (gamemission == Mission::pack_tnt) ? s_T1TEXT
                : (gamemission == Mission::pack_plut)       ? s_P1TEXT
                                                            : s_C1TEXT;
            break;
        case 11:
            finaleflat = bgflat11;
            finaletext = (gamemission == Mission::pack_tnt) ? s_T2TEXT
                : (gamemission == Mission::pack_plut)       ? s_P2TEXT
                                                            : s_C2TEXT;
            break;
        case 20:
            finaleflat = bgflat20;
            finaletext = (gamemission == Mission::pack_tnt) ? s_T3TEXT
                : (gamemission == Mission::pack_plut)       ? s_P3TEXT
                                                            : s_C3TEXT;
            break;
        case 30:
            finaleflat = bgflat30;
            finaletext = (gamemission == Mission::pack_tnt) ? s_T4TEXT
                : (gamemission == Mission::pack_plut)       ? s_P4TEXT
                                                            : s_C4TEXT;
            break;
        case 15:
            finaleflat = bgflat15;
            finaletext = (gamemission == Mission::pack_tnt) ? s_T5TEXT
                : (gamemission == Mission::pack_plut)       ? s_P5TEXT
                                                            : s_C5TEXT;
            break;
        case 31:
            finaleflat = bgflat31;
            finaletext = (gamemission == Mission::pack_tnt) ? s_T6TEXT
                : (gamemission == Mission::pack_plut)       ? s_P6TEXT
                                                            : s_C6TEXT;
            break;
        default:
            // Ouch.
            break;
        }
        if (gamemission == Mission::pack_nerve && gamemap == 8) {
            finaleflat = bgflat06;
            finaletext = s_C6TEXT;
        }
        break;
        // Ty 08/27/98 - end gamemission logic
    }

    // Indeterminate.
    default: // Ty 03/30/98 - not externalized
        finaleflat = "F_SKY1"; // Not used anywhere else.
        finaletext = s_C1TEXT; // FIXME - other text, music?
        break;
    }

    if (m_game->finaleShortcut()) {
        switch (gamemode) {
        case shareware:
        case registered:
        case retail:
            switch (gameepisode) {
            case 1:
                finaleflat = bgflatE1;
                finaletext = s_E1TEXT;
                break;
            case 2:
                finaleflat = bgflatE2;
                finaletext = s_E2TEXT;
                break;
            case 3:
                finaleflat = bgflatE3;
                finaletext = s_E3TEXT;
                break;
            case 4:
            default:
                finaleflat = bgflatE4;
                finaletext = s_E4TEXT;
                break;
            }
            break;
        case commercial:
            if (gamemission == Mission::pack_nerve) {
                finaleflat = bgflat06;
                finaletext = s_C6TEXT;
            } else {
                finaleflat = bgflat30;
                finaletext = (gamemission == Mission::pack_tnt) ? s_T4TEXT
                    : (gamemission == Mission::pack_plut)       ? s_P4TEXT
                                                                : s_C4TEXT;
            }
            break;
        case indetermined:
            break;
        }
    }
    finalestage = 0;
    finalecount = 0;
    midstage = 0;
    acceleratestage = 0;
}

void FinaleScreen::tick() {
    if (finalestage == 2) {
        for (auto& ev : m_game->m_input.getEvents()) {
            if (!ev.m_down || castdeath) continue;
            castDeath();
            break;
        }
    }

    if (m_game->m_mapInfoManager.finaleTicker()) {
        return;
    }

    float speed = m_game->hasDemoCompatibility() ? TEXTSPEED : getTextSpeed();
    GameMode gamemode = WadManager::get()->getGameMode();
    int gameepisode = m_game->m_map.m_episode;

    if (!m_game->hasDemoCompatibility())
        checkForAccelerate(); // killough 3/28/98: check for acceleration
    else if (gamemode == commercial && finalecount > 50) // check for skipping
        for (size_t i = 0; i < m_game->m_maxPlayers; i++)
            if (m_game->m_playerInfo[i].m_player && m_game->m_playerInfo[i].m_player->cmd.buttons)
                goto next_level; // go on to the next level

    // advance animation
    finalecount++;

    if (finalestage == 2) castTick();

    if (!finalestage) {
        /* killough 2/28/98: changed to allow acceleration */
        if (finalecount > strlen(finaletext) * speed + (midstage ? NEWTEXTWAIT : TEXTWAIT) ||
            (midstage && acceleratestage)) {
            if (gamemode != commercial) // Doom 1 / Ultimate Doom episode end
            { // with enough time, it's automatic
                if (gameepisode == 3)
                    startScroll(NULL, NULL, NULL, true);
                else
                    startPostFinale();
            } else { // you must press a button to continue in Doom 2
                if (!m_game->hasDemoCompatibility() && midstage) {
                next_level:
                    if (showCast())
                        startCast(NULL, NULL, true); // cast of Doom 2 characters
                    else
                        m_game->m_gameAction = ga_worlddone; // next level, e.g. MAP07
                }
            }
        }
    }
}

void FinaleScreen::castDeath() {
    // go into death frame
    castdeath = true;
    caststate = &m_game->m_states[m_game->m_mobjInfo[castorder[castnum].type].m_deathstate];
    casttics = caststate->m_tics;
    castframes = 0;
    castattacking = false;
    if (m_game->m_mobjInfo[castorder[castnum].type].m_deathsound) {
        m_game->startVoidSound(m_game->m_mobjInfo[castorder[castnum].type].m_deathsound);
    }
}

float FinaleScreen::getTextSpeed() {
    return midstage ? NEWTEXTSPEED : (midstage = acceleratestage) ? acceleratestage = 0, NEWTEXTSPEED : TEXTSPEED;
}

void FinaleScreen::checkForAccelerate() {
    // check for button presses to skip delays
    for (auto& playerInfo : m_game->m_playerInfo) {
        if (!playerInfo.m_inGame || !playerInfo.m_player) continue;
        Player* player = playerInfo.m_player;
        if (player->cmd.buttons & BT_ATTACK) {
            if (!player->attackdown) acceleratestage = 1;
            player->attackdown = true;
        } else
            player->attackdown = false;

        if (player->cmd.buttons & BT_USE) {
            if (!player->usedown) acceleratestage = 1;
            player->usedown = true;
        } else
            player->usedown = false;
    }
}

bool FinaleScreen::showCast() const {
    Mission gamemission = WadManager::get()->getMission();
    int gamemap = m_game->m_map.m_mapNum;
    return gamemap == 30 || (gamemission == Mission::pack_nerve && m_game->allowIncompatibility() && gamemap == 8) ||
        m_game->finaleShortcut();
}

void FinaleScreen::startScroll(const char* right, const char* left, const char* music, bool loopMusic) {
    WadManager* wm = WadManager::get();
    scrollpic1 = right ? right : pfub1;
    scrollpic2 = left ? left : pfub2;
    finalecount = 0;
    finalestage = 1;

    end_patches_exist = wm->lumpExists("END0") && wm->lumpExists("END1") && wm->lumpExists("END2") &&
        wm->lumpExists("END3") && wm->lumpExists("END4") && wm->lumpExists("END5") && wm->lumpExists("END6");

    if (music) {
        if (!m_game->playSong(music, loopMusic)) spdlog::warn("Finale scroll music not found: {}", music);
    } else if (wm->lumpExists("D_BUNNY"))
        m_game->playSong(mus_bunny, loopMusic);
    else {
        spdlog::warn("Finale scroll music unspecified");
        m_game->stopSong();
    }
}

void FinaleScreen::startPostFinale() {
    finalecount = 0;
    finalestage = 1;
}

void FinaleScreen::startCast(const char* background, const char* music, bool loopMusic) {
    GameMode gamemode = WadManager::get()->getGameMode();

    castorder = (gamemode == commercial ? castorder_d2.data() : castorder_d1.data());
    castbackground = (background ? background : bgcastcall);

    castnum = 0;
    caststate = &m_game->m_states[m_game->m_mobjInfo[castorder[castnum].type].m_seestate];
    casttics = caststate->m_tics;
    castdeath = false;
    finalestage = 2;
    castframes = 0;
    castonmelee = 0;
    castattacking = false;

    if (music) {
        if (!m_game->playSong(music, loopMusic)) spdlog::warn("Finale cast music not found: {}", music);
    } else if (gamemode == commercial) {
        m_game->playSong(mus_evil, loopMusic);
    } else {
        spdlog::warn("Finale cast music unspecified");
        m_game->stopSong();
    }
}

void FinaleScreen::castTick() {
    auto& mobjinfo = m_game->m_mobjInfo;
    auto& states = m_game->m_states;

    if (--casttics > 0) return; // not time to change state yet

    if (caststate->m_tics == -1 || caststate->m_nextState == S_NULL) {
        // switch from deathstate to next monster
        castnum++;
        castdeath = false;
        if (castorder[castnum].name == NULL) castnum = 0;
        if (mobjinfo[castorder[castnum].type].m_seesound)
            m_game->startVoidSound(mobjinfo[castorder[castnum].type].m_seesound);
        caststate = &states[mobjinfo[castorder[castnum].type].m_seestate];
        castframes = 0;
    } else {
        // just advance to next state in animation
        if (caststate == &states[S_PLAY_ATK1]) goto stopattack; // Oh, gross hack!
        int st = caststate->m_nextState;
        caststate = &states[st];
        castframes++;
        int sfx;

        // sound hacks....
        switch (st) {
        case S_PLAY_ATK1:
            sfx = sfx_dshtgn;
            break;
        case S_POSS_ATK2:
            sfx = sfx_pistol;
            break;
        case S_SPOS_ATK2:
            sfx = sfx_shotgn;
            break;
        case S_VILE_ATK2:
            sfx = sfx_vilatk;
            break;
        case S_SKEL_FIST2:
            sfx = sfx_skeswg;
            break;
        case S_SKEL_FIST4:
            sfx = sfx_skepch;
            break;
        case S_SKEL_MISS2:
            sfx = sfx_skeatk;
            break;
        case S_FATT_ATK8:
        case S_FATT_ATK5:
        case S_FATT_ATK2:
            sfx = sfx_firsht;
            break;
        case S_CPOS_ATK2:
        case S_CPOS_ATK3:
        case S_CPOS_ATK4:
            sfx = sfx_shotgn;
            break;
        case S_TROO_ATK3:
            sfx = sfx_claw;
            break;
        case S_SARG_ATK2:
            sfx = sfx_sgtatk;
            break;
        case S_BOSS_ATK2:
        case S_BOS2_ATK2:
        case S_HEAD_ATK2:
            sfx = sfx_firsht;
            break;
        case S_SKULL_ATK2:
            sfx = sfx_sklatk;
            break;
        case S_SPID_ATK2:
        case S_SPID_ATK3:
            sfx = sfx_shotgn;
            break;
        case S_BSPI_ATK2:
            sfx = sfx_plasma;
            break;
        case S_CYBER_ATK2:
        case S_CYBER_ATK4:
        case S_CYBER_ATK6:
            sfx = sfx_rlaunc;
            break;
        case S_PAIN_ATK3:
            sfx = sfx_sklatk;
            break;
        default:
            sfx = 0;
            break;
        }

        if (sfx) m_game->startVoidSound(sfx);
    }

    if (castframes == 12) {
        // go into attack frame
        castattacking = true;
        if (castonmelee)
            caststate = &states[mobjinfo[castorder[castnum].type].m_meleestate];
        else
            caststate = &states[mobjinfo[castorder[castnum].type].m_missilestate];
        castonmelee ^= 1;
        if (caststate == &states[S_NULL]) {
            if (castonmelee)
                caststate = &states[mobjinfo[castorder[castnum].type].m_meleestate];
            else
                caststate = &states[mobjinfo[castorder[castnum].type].m_missilestate];
        }
    }

    if (castattacking) {
        if (castframes == 24 || caststate == &states[mobjinfo[castorder[castnum].type].m_seestate]) {
        stopattack:
            castattacking = false;
            castframes = 0;
            caststate = &states[mobjinfo[castorder[castnum].type].m_seestate];
        }
    }

    casttics = caststate->m_tics;
    if (casttics == -1) casttics = 15;
}

void FinaleScreen::castPrint(GUIRenderer& renderer, std::string_view text) {
    int cx;

    auto& font = Font::getHudFont();
    // find width
    int width = 0;

    for (char c : text) {
        c = toupper(c) - HU_FONTSTART;
        if (c < 0 || c > HU_FONTSIZE) {
            width += 4;
            continue;
        }

        int w = font.m_textures[c].m_patch->m_width;
        width += w;
    }

    // draw it
    cx = 160 - width / 2;
    for (char c : text) {
        c = toupper(c) - HU_FONTSTART;
        if (c < 0 || c > HU_FONTSIZE) {
            cx += 4;
            continue;
        }

        int w = font.m_textures[c].m_patch->m_width;
        // CPhipps - patch drawing updated
        renderer.drawTexture(cx, 180, font.m_textures[c], false, CR_DEFAULT, VPT_STRETCH);
        cx += w;
    }
}

void FinaleScreen::castDraw(GUIRenderer& renderer) {
    // e6y: wide-res
    renderer.clearBorder();
    // erase the entire screen to a background
    // CPhipps - patch drawing updated
    renderer.drawTexture(0, 0, castbackground, true, CR_DEFAULT, VPT_STRETCH); // Ty 02/30/98 bg texture extern

    castPrint(renderer, *(castorder[castnum].name));

    // draw the current frame in the middle of the screen
    auto& sprdef = m_game->m_spriteDefs[caststate->m_sprite];
    auto& sprframe = sprdef.m_spriteFrames[caststate->m_frame & FF_FRAMEMASK];
    short lump = sprframe.m_idx[0];
    bool flip = bool(sprframe.m_flip & 1);

    auto& entry = WadManager::get()->getSprites()[lump];

    // horrible hack, but its fine for just the finale
    renderer.drawTexture(
        160, 170, entry.m_lump->m_name, false, CR_DEFAULT, PatchTranslation(VPT_STRETCH | (flip ? VPT_FLIP : 0)));
}

void FinaleScreen::bunnyScroll(GUIRenderer& renderer) {
    char name[10];
    int stage;

    WadManager* wm = WadManager::get();

    if (finalecount == 0) {
        auto p1 = wm->getTexture(scrollpic1);
        auto p2 = wm->getTexture(scrollpic2);

        p2width = p2.m_patch->m_width;
        if (p1.m_patch->m_width == 320) {
            // Unity or original PFUBs.
            p1offset = (p2width - 320) / 2;
        } else {
            // Widescreen mod PFUBs.
            p1offset = 0;
        }
    }

    {
        int scrolled = 320 - (finalecount - 230) / 2;
        if (scrolled <= 0) {
            renderer.drawTexture(0, 0, scrollpic2, true, CR_DEFAULT, VPT_STRETCH);
        } else if (scrolled >= 320) {
            renderer.drawTexture(p1offset, 0, scrollpic1, true, CR_DEFAULT, VPT_STRETCH);
            if (p1offset > 0) renderer.drawTexture(-320, 0, scrollpic2, true, CR_DEFAULT, VPT_STRETCH);
        } else {
            renderer.drawTexture(p1offset + 320 - scrolled, 0, scrollpic1, true, CR_DEFAULT, VPT_STRETCH);
            renderer.drawTexture(-scrolled, 0, scrollpic2, true, CR_DEFAULT, VPT_STRETCH);
        }
        if (p2width == 320) renderer.clearBorder();
    }

    if (!end_patches_exist) return;

    if (finalecount < 1130) return;
    if (finalecount < 1180) {
        // CPhipps - patch drawing updated
        renderer.drawTexture((320 - 13 * 8) / 2.f, (200 - 8 * 8) / 2.f, "END0", false, CR_DEFAULT, VPT_STRETCH);
        laststage = 0;
        return;
    }

    stage = (finalecount - 1180) / 5;
    if (stage > 6) stage = 6;
    if (stage > laststage) {
        m_game->startVoidSound(sfx_pistol);
        laststage = stage;
    }

    snprintf(name, sizeof name, "END%i", stage);
    // CPhipps - patch drawing updated
    renderer.drawTexture((320 - 13 * 8) / 2.f, (200 - 8 * 8) / 2.f, name, false, CR_DEFAULT, VPT_STRETCH);
}

void FinaleScreen::textWrite(GUIRenderer& renderer) {
    auto& fbi = App::get()->getRenderer()->getFramebuffer()->getFramebufferInfo();

    if (finalepatch) {
        renderer.clearBorder();
        renderer.drawTexture(0, 0, finalepatch, true, CR_DEFAULT, VPT_STRETCH);
    } else
        renderer.fillTexture(0, 0, finaleflat, fbi.width, fbi.height, VPT_STRETCH);

    { // draw some of the text onto the screen
        int cx = 10;
        int cy = 10;
        const char* ch = finaletext; // CPhipps - const
        int count = (int)((float)(finalecount - 10) / getTextSpeed()); // phares
        int w;

        if (count < 0) count = 0;

        for (; count; count--) {
            int c = *ch++;

            if (!c) break;

            if (c == '\n') {
                cx = 10;
                cy += 11;
                continue;
            }

            c = toupper(c) - HU_FONTSTART;
            if (c < 0 || c > HU_FONTSIZE) {
                cx += 4;
                continue;
            }

            w = Font::getHudFont().m_textures[c].m_patch->m_width;
            if (cx + w > fbi.width) break;

            // CPhipps - patch drawing updated
            renderer.drawTexture(cx, cy, Font::getHudFont().m_textures[c], false, CR_DEFAULT, VPT_STRETCH);
            cx += w;
        }
    }
}

void FinaleScreen::draw(GUIRenderer& renderer) {
    if (m_game->m_mapInfoManager.finaleDrawer(renderer)) {
        return;
    }
    if (finalestage == 2) {
        castDraw(renderer);
        return;
    }

    GameMode gamemode = WadManager::get()->getGameMode();
    int gameepisode = m_game->m_map.m_episode;

    if (!finalestage)
        textWrite(renderer);
    else {
        const char* finalelump = NULL;

        // Allows use of HELP2 screen for PWADs under DOOM 1
        bool showhelp2 = (gamemode == retail && m_game->m_pwadHelp2Check) || gamemode <= registered;

        switch (gameepisode) {
        // CPhipps - patch drawing updated
        case 1:
            finalelump = showhelp2 ? "HELP2" : "CREDIT";
            break;
        case 2:
            finalelump = "VICTORY2";
            break;
        case 3:
            bunnyScroll(renderer);
            break;
        case 4:
            finalelump = "ENDPIC";
            break;
        }

        if (finalelump) {
            renderer.clearBorder(); // e6y: wide-res
            renderer.drawTexture(0, 0, finalelump, true, CR_DEFAULT, VPT_STRETCH);
        }
    }
}

bool FinaleScreen::doomTicker() {
    bool next_level = false;
    const int TEXTSPEED = 3;
    const int TEXTWAIT = 250;
    const int NEWTEXTWAIT = 1000;

    if (!m_game->hasDemoCompatibility())
        checkForAccelerate();
    else {
        for (size_t i = 0; i < m_game->m_maxPlayers; i++) {
            if (m_game->m_playerInfo[i].m_player && m_game->m_playerInfo[i].m_player->cmd.buttons) {
                next_level = true;
            }
        }
    }

    if (!next_level) {
        // advance animation
        finalecount++;

        if (!finalestage) {
            float speed = m_game->hasDemoCompatibility() ? TEXTSPEED : getTextSpeed();

            if (!finaletext || finalecount > strlen(finaletext) * speed + (midstage ? NEWTEXTWAIT : TEXTWAIT) ||
                (midstage && acceleratestage))
                next_level = true;
        }
    }

    auto& mi = m_game->m_mapInfoManager;

    if (next_level) {
        if (mi.m_doomEndData) {
            if (mi.m_doomEndData->end == dmi_end_game_cast) {
                startCast(mi.m_doomEndData->end_pic, mi.m_doomEndData->music, mi.m_doomEndData->loop_music);
                return false; // let go of finale ownership
            } else if (mi.m_doomEndData->end == dmi_end_game_scroll) {
                startScroll(mi.m_doomEndData->end_pic,
                            mi.m_doomEndData->end_pic_b,
                            mi.m_doomEndData->music,
                            mi.m_doomEndData->loop_music);
                return true; // keep finale ownership (legacy has game assumptions)
            } else {
                startPostFinale();
                return true; // keep finale ownership (legacy has game assumptions)
            }
        } else
            m_game->m_gameAction = ga_worlddone; // next level, e.g. MAP07
    }

    return true; // keep finale ownership
}

bool FinaleScreen::uTicker() {
    int next_level = false;
    const int TEXTSPEED = 3;
    const int TEXTWAIT = 250;
    const int NEWTEXTWAIT = 1000;

    if (!m_game->hasDemoCompatibility() || m_game->allowIncompatibility())
        checkForAccelerate();
    else {
        for (size_t i = 0; i < m_game->m_maxPlayers; i++) {
            if (m_game->m_playerInfo[i].m_player && m_game->m_playerInfo[i].m_player->cmd.buttons) {
                next_level = true;
            }
        }
    }

    if (!next_level) {
        // advance animation
        finalecount++;

        if (!finalestage) {
            float speed = m_game->hasDemoCompatibility() ? TEXTSPEED : getTextSpeed();

            if (finalecount > strlen(finaletext) * speed + (midstage ? NEWTEXTWAIT : TEXTWAIT) ||
                (midstage && acceleratestage))
                next_level = true;
        }
    }

    auto& mi = m_game->m_mapInfoManager;

    if (next_level) {
        if (mi.m_uCurrentMap->endpic[0] && (std::string_view(mi.m_uCurrentMap->endpic) == "-")) {
            if (!utils::icompare(mi.m_uCurrentMap->endpic, "$CAST")) {
                startCast(NULL, NULL, true);
                return false; // let go of finale ownership
            } else {
                finalecount = 0;
                finalestage = 1;
                if (!utils::icompare(mi.m_uCurrentMap->endpic, "$BUNNY"))
                    startScroll(NULL, NULL, NULL, true);
                else if (!utils::icompare(mi.m_uCurrentMap->endpic, "!"))
                    return false; // let go of finale ownership
            }
        } else
            m_game->m_gameAction = ga_worlddone; // next level, e.g. MAP07
    }

    return true; // keep finale ownership
}

void FinaleScreen::doomDrawer(GUIRenderer& renderer) {
    auto& mi = m_game->m_mapInfoManager;
    if (!finalestage || !mi.m_doomEndData)
        textWrite(renderer);
    else if (mi.m_doomEndData->end == dmi_end_game_scroll)
        bunnyScroll(renderer);
    else {
        // e6y: wide-res
        renderer.clearBorder();
        renderer.drawTexture(0, 0, mi.m_doomEndData->end_pic, true, CR_DEFAULT, VPT_STRETCH);
    }
}

void FinaleScreen::uDrawer(GUIRenderer& renderer) {
    auto& mi = m_game->m_mapInfoManager;
    if (!finalestage || !mi.m_uCurrentMap->endpic[0] || (strcmp(mi.m_uCurrentMap->endpic, "-") == 0))
        textWrite(renderer);
    else if (strcmp(mi.m_uCurrentMap->endpic, "$BUNNY") == 0)
        bunnyScroll(renderer);
    else {
        // e6y: wide-res
        renderer.clearBorder();
        renderer.drawTexture(0, 0, mi.m_uCurrentMap->endpic, true, CR_DEFAULT, VPT_STRETCH);
    }
}

}