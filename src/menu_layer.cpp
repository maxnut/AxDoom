#include "menu_layer.hpp"
#include "doom/defs.hpp"
#include "doom/game.hpp"
#include "doom/strings.hpp"
#include "engine/core/app.hpp"
#include "menu.hpp"
#include "stretch.hpp"
#include "wad_manager.hpp"
#include <cstring>
#include <format>
#include <random>

using namespace doom;

void MenuLayer::newGame(MenuLayer* menuLayer, int choice) {
    if (menuLayer->getGame()->m_demoRecording) return;

    if (menuLayer->m_game->m_episodes.size() <= 1) {
        menuLayer->setCurrentMenu(MenuKind::SkillMenu);
    } else {
        menuLayer->setCurrentMenu(MenuKind::EpisodeMenu);
    }
}

void MenuLayer::quitGame(MenuLayer* menuLayer, int choice) {
    std::random_device rd;
    std::mt19937 gen(rd());
    std::uniform_int_distribution<> distr(0, NUM_QUITMESSAGES - 1);

    // We pick index 0 which is language sensitive,
    // or one at random, between 1 and maximum number.
    // Ty 03/27/98 - externalized DOSY as a string s_DOSY that's in the sprintf
    // if (language != english)
    //     snprintf(endstring, sizeof(endstring), "%s\n\n%s", s_DOSY, *endmsg[0]);
    // else // killough 1/18/98: fix endgame message calculation:
    std::string endstring = std::format("{}\n\n{}", *endmsg[distr(gen)], s_DOSY);

    // if (dsda_SkipQuitPrompt())
    //     M_QuitResponse(true);
    // else
    menuLayer->startMessage(endstring, quitResponse, true);
    menuLayer->m_currentMenu = nullptr;
}

void MenuLayer::quitResponse(MenuLayer* menuLayer, int choice) {
    if (choice) exit(0);
}

void MenuLayer::selectSkill(MenuLayer* menuLayer, int choice) {
    if (menuLayer->m_newGame) {
        menuLayer->m_newGame(menuLayer->m_chosenEpisode, choice);
    }
}

void MenuLayer::selectEpisode(MenuLayer* menuLayer, int choice) {
    menuLayer->m_chosenEpisode = choice;
    menuLayer->setCurrentMenu(MenuKind::SkillMenu);
}

void MenuLayer::saveGame(MenuLayer* menuLayer, int choice) {
    if (menuLayer->m_game->m_gameState != GS_LEVEL) return;
    menuLayer->setCurrentMenu(MenuKind::SaveMenu);
}

void MenuLayer::loadGame(MenuLayer* menuLayer, int choice) {
    menuLayer->setCurrentMenu(MenuKind::LoadMenu);
}

MenuLayer::MenuLayer(doom::Game* game, SettingsManager& settingsManager, MapSession& mapSession)
    : m_game(game)
    , m_settingsManager(settingsManager)
    , m_mapSession(mapSession)
    , m_menuFont(Font::getHudFont()) {
    m_guiRenderer = std::make_unique<GUIRenderer>();
    auto mainMenu = std::make_unique<MainMenu>(m_guiRenderer.get(), this);
    if (WadManager::get()->getGameMode() == doom::commercial) {
        mainMenu->y += 8;
    }
    m_menus[(size_t)MenuKind::MainMenu] = std::move(mainMenu);
    m_menus[(size_t)MenuKind::EpisodeMenu] = std::make_unique<EpisodeMenu>(m_guiRenderer.get(), this);
    m_menus[(size_t)MenuKind::SkillMenu] = std::make_unique<SkillMenu>(m_guiRenderer.get(), this);
    m_menus[(size_t)MenuKind::SaveMenu] = std::make_unique<SaveMenu>(m_guiRenderer.get(), this);
    m_menus[(size_t)MenuKind::LoadMenu] = std::make_unique<LoadMenu>(m_guiRenderer.get(), this);

    Input::addKeyCallback([&](Key key, bool down) { keyCallback(key, down); });
}

void MenuLayer::onInit() {
    m_skullAnimationCounter = 8 * (1.f / 35.f);

    dsda_EvaluatePatchScale();
    dsda_SetupStretchParams();
    App::get()->getRenderer()->addResizeCallback([](glm::vec2 size) {
        dsda_EvaluatePatchScale();
        dsda_SetupStretchParams();
    });

    auto& skillMenu = m_menus[(size_t)MenuKind::SkillMenu];
    skillMenu->lastOn = 3;
    for (size_t i = 0; i < m_game->m_skillInfos.size(); i++) {
        auto& skill = m_game->m_skillInfos[i];

        MenuItem item;
        if (skill.pic_name) {
            strncpy(item.name, skill.pic_name, 8);
        }
        item.alttext = skill.name;
        item.color = skill.text_color;

        item.routine = MenuLayer::selectSkill;
        item.alphaKey = skill.key;

        if (skill.flags & SI_DEFAULT_SKILL) skillMenu->lastOn = i;

        skillMenu->menuitems.push_back(item);
    }

    if (skillMenu->lastOn >= m_game->m_skillInfos.size()) skillMenu->lastOn = m_game->m_skillInfos.size() - 1;

    auto& epiMenu = m_menus[(size_t)MenuKind::EpisodeMenu];
    for (auto& episode : m_game->m_episodes) {
        MenuItem item;
        item.status = 1;
        if (!episode.pic_name.empty()) {
            strncpy(item.name, episode.pic_name.c_str(), 8);
        }
        item.alttext = episode.name.c_str();
        item.routine = selectEpisode;
        item.alphaKey = episode.key;
        epiMenu->menuitems.push_back(item);
    }

    if (!m_game->isRaven()) {
        if (epiMenu->menuitems.size() <= 4) {
            epiMenu->y = 63;
        } else {
            epiMenu->y = 63 - (epiMenu->menuitems.size() - 4) * (LINEHEIGHT / 2);
        }
    }

    if (m_game->m_episodes.size() > 1)
        skillMenu->prevMenu = epiMenu.get();
    else
        skillMenu->prevMenu = m_menus[(size_t)MenuKind::MainMenu].get();

    if (!m_game->isRaven()) {
        if (WadManager::get()->getGameMode() == commercial) {
            auto& mainMenu = m_menus[(size_t)MenuKind::MainMenu];
            mainMenu->y += 8;
            // if (!extended_help_count) {
            mainMenu->menuitems[4] = mainMenu->menuitems[5];
            mainMenu->menuitems.resize(5);
            // }
        }
    }
}

void MenuLayer::update() {
    for (auto& event : m_keyboardEvents) {
        if (m_toggleState && m_currentMenu && !m_currentMenu->keyCallback(event.first, event.second)) {
            m_keyboardEvents.clear();
            return;
        }

        if (event.second) {
            if (m_message.empty()) {
                responder(event.first);
            } else {
                messageResponder(event.first);
            }
        }
    }
    m_keyboardEvents.clear();

    if (!m_toggleState) return;

    auto& input = App::get()->getInput();

    m_skullAnimationCounter -= App::get()->getDeltaTime();
    if (m_skullAnimationCounter <= 0) {
        m_whichSkull ^= 1;
        m_skullAnimationCounter = 8 * (1.f / 35.f);
    }

    if (!m_currentMenu) return;

    m_currentMenu->update();
}

void MenuLayer::draw() {
    if (m_game->m_gameState == GS_DEMOSCREEN) {
        m_guiRenderer->drawTexture(0, 0, "TITLEPIC", true, 0, VPT_STRETCH);
    }

    if (!m_toggleState) return;

    if (!m_message.empty()) {
        std::string ms = m_message;
        char* p = ms.data();

        int y = 100 - getStringHeight(m_message) / 2;
        while (*p) {
            char *string = p, c;
            while ((c = *p) && *p != '\n') p++;
            *p = 0;
            writeText(160 - getStringWidth(string) / 2, y, string, 0);
            y += m_menuFont.m_lineHeight;
            if ((*p = c)) p++;
        }
        return;
    }

    if (!m_currentMenu) return;

    m_currentMenu->draw();

    int x = m_currentMenu->x;
    int y = m_currentMenu->y;
    size_t max = m_currentMenu->menuitems.size();
    size_t lumps_missing = 0;

    for (size_t i = 0; i < max; i++) {
        if (m_currentMenu->menuitems[i].status != -1 &&
            (!m_currentMenu->menuitems[i].name[0] || !WadManager::get()->lumpExists(m_currentMenu->menuitems[i].name)))
            ++lumps_missing;
    }

    if (!lumps_missing) {
        for (size_t i = 0; i < max; i++) {
            if (m_currentMenu->menuitems[i].name[0])
                m_guiRenderer->drawTexture(
                    x, y, m_currentMenu->menuitems[i].name, m_currentMenu->menuitems[i].color, false, VPT_STRETCH);

            y += LINEHEIGHT;
        }
    } else {
        for (size_t i = 0; i < max; i++) {
            const char* alttext = m_currentMenu->menuitems[i].alttext;

            if (alttext)
                writeText(x, y + 8 - (getStringHeight(alttext) / 2), alttext, m_currentMenu->menuitems[i].color);

            y += LINEHEIGHT;
        }
    }

    // DRAW SKULL
    if (max > 0)
        // CPhipps - patch drawing updated
        m_guiRenderer->drawTexture(x + SKULLXOFF,
                                   m_currentMenu->y - 5 + m_itemOn * LINEHEIGHT,
                                   skullName[m_whichSkull],
                                   false,
                                   0,
                                   VPT_STRETCH);

    m_currentMenu->lastOn = m_itemOn;
}

void MenuLayer::toggle(bool state) {
    if (m_toggleState == state) {
        return;
    }
    m_toggleState = state;
    if (m_currentMenu) m_currentMenu->onOpen();
}

void MenuLayer::setCurrentMenu(MenuKind menu) {
    m_currentMenu = m_menus[(size_t)menu].get();
    m_itemOn = m_currentMenu->lastOn;
    if (m_currentMenu && m_toggleState) m_currentMenu->onOpen();
}

void MenuLayer::drawString(int cx, int cy, int color, std::string_view string) {
    int spacing = -1;

    for (char c : string) {
        c = toupper(c) - HU_FONTSTART;
        if (c < 0 || c > HU_FONTSIZE) {
            cx += m_menuFont.m_spaceWidth;
            continue;
        }
        int w = m_menuFont.m_textures[c].m_patch->m_width;
        if (cx + w > 320) break;

        // V_DrawpatchTranslated() will draw the string in the
        // desired color, colrngs[color]

        // CPhipps - patch drawing updated
        m_guiRenderer->drawTexture(
            cx, cy, m_menuFont.m_textures[c], false, color, PatchTranslation(VPT_STRETCH | VPT_TRANS));
        // The screen is cramped, so trim one unit from each
        // character so they butt up against each other.
        // cx += w + g_menu_font_spacing;
        cx += w + spacing;
    }
}

void MenuLayer::drawStringCentered(int cx, int cy, int color, std::string_view string) {
    drawString(cx - getPixelWidth(string) / 2, cy, color, string);
}

int MenuLayer::getPixelWidth(std::string_view string) {
    int len = 0;
    int spacing = -1;

    for (char c : string) {
        c = toupper(c) - HU_FONTSTART;
        if (c < 0 || c > HU_FONTSIZE) {
            len += m_menuFont.m_spaceWidth;
            continue;
        }
        len += m_menuFont.m_textures[c].m_patch->m_width;
        // len += g_menu_font_spacing;
        len += spacing;
    }
    // len -= g_menu_font_spacing; // replace what you took away on the last char only
    len -= spacing; // replace what you took away on the last char only
    return len;
}

void MenuLayer::writeText(int x, int y, std::string_view string, int cm) {
    int w;
    int cx;
    int cy;
    int flags;

    cx = x;
    cy = y;

    flags = VPT_STRETCH;
    if (cm != 0) flags |= VPT_TRANS;

    for (char c : string) {
        if (c == '\n') {
            cx = x;
            cy += 12;
            continue;
        }

        c = toupper(c) - HU_FONTSTART;
        if (c < 0 || c >= HU_FONTSIZE) {
            cx += 4;
            continue;
        }

        w = m_menuFont.m_textures[c].m_patch->m_width;
        if (cx + w > 320) break;
        // proff/nicolas 09/20/98 -- changed for hi-res
        // CPhipps - patch drawing updated
        m_guiRenderer->drawTexture(cx, cy, m_menuFont.m_textures[c], false, cm, PatchTranslation(flags));
        cx += w;
    }
}

int MenuLayer::getStringWidth(std::string_view string) {
    int w = 0;
    for (char c : string)
        w += (c = std::toupper(c) - HU_FONTSTART) < 0 || c >= HU_FONTSIZE ? m_menuFont.m_spaceWidth
                                                                          : m_menuFont.m_textures[c].m_patch->m_width;
    return w;
}

int MenuLayer::getStringHeight(std::string_view string) {
    int h = m_menuFont.m_height;
    for (char c : string) // killough 1/31/98
        if (c == '\n') h += m_menuFont.m_lineHeight;
    return h;
}

void MenuLayer::startMessage(const std::string& message, std::function<void(MenuLayer*, int)> routine, bool input) {
    m_messageLastMenu = m_currentMenu;
    m_message = message;
    m_messageRoutine = routine;
}

void MenuLayer::responder(Key key) {
    if (key == Key::Escape) {
        if (getState()) {
            m_game->startVoidSound(m_game->m_sfxSwtchx);
            toggle(false);
        } else {
            m_game->startVoidSound(m_game->m_sfxSwtchn);
            setAndToggleMenu(MenuKind::MainMenu);
        }
    }

    if (!m_toggleState || !m_currentMenu) return;

    if (key == Key::Up) {
        if (m_itemOn == 0) {
            m_itemOn = m_currentMenu->menuitems.size() - 1;
        } else {
            m_itemOn--;
        }
        m_game->startVoidSound(m_game->m_sfxMenu);
    }
    if (key == Key::Down) {
        if (m_itemOn + 1 >= m_currentMenu->menuitems.size()) {
            m_itemOn = 0;
        } else {
            m_itemOn++;
        }
        m_game->startVoidSound(m_game->m_sfxMenu);
    }
    if (key == Key::Enter && m_currentMenu->menuitems[m_itemOn].routine) {
        m_currentMenu->menuitems[m_itemOn].routine(this, m_itemOn);
        m_game->startVoidSound(m_game->m_sfxPistol);
    }
}

void MenuLayer::messageResponder(Key key) {
    int conf = 2;

    if (key == Key::Enter || key == Key::Y) {
        conf = 1;
    } else if (key == Key::N || key == Key::Escape || key == Key::Backspace) {
        conf = 0;
    }

    if (conf == 2) return;

    if (m_messageRoutine) {
        m_messageRoutine(this, conf);
    }

    m_message = "";
    m_currentMenu = m_messageLastMenu;
    m_game->startVoidSound(m_game->m_sfxSwtchx);
}

void MenuLayer::drawTabs(const char** pages, int page, int m, int y) {
    int x = 0;
    int w = 0;
    int i = 0;
    int start_i = 0;
    int end_i = m - 1;
    int s = (m / 2); // halfway point

    int cr_tab = 0;
    int cr_tab_highlight = 1;

    
    if (page > s) {
        while (pages[page + i] != NULL) i++;

        if (i <= s) {
            start_i = page + i - m;
            end_i = page + i;
        } else {
            start_i = page - s;
            end_i = page + s;
        }
    }

    
    for (i = start_i; (i <= end_i && pages[i] != NULL); i++) {
        w = getPixelWidth(pages[i]);
        x += w + 6;
    }
    x = (320 - x) / 2;

    
    if (start_i > 0) drawString(x - getPixelWidth("<-") - 2, y, cr_tab, "<-");
    if (pages[i] != NULL) drawString(320 - x + 2, y, cr_tab, "->");

    
    for (i = start_i; (i <= end_i && pages[i] != NULL); i++) {
        drawString(x, y, i == page ? cr_tab_highlight : cr_tab, pages[i]);

        w = getPixelWidth(pages[i]);
        x += w + 6;
    }
}

void MenuLayer::keyCallback(Key key, bool down) {
    m_keyboardEvents.push_back({key, down});
}