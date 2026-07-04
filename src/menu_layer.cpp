#include "menu_layer.hpp"
#include "doom/defs.hpp"
#include "doom/game.hpp"
#include "engine/core/app.hpp"
#include "stretch.hpp"
#include "wad_manager.hpp"
#include <cstring>

using namespace doom;

constexpr int SKULLXOFF = -32;
constexpr int LINEHEIGHT = 16;
static const char skullName[2][9] = {"M_SKULL1", "M_SKULL2"};

void MenuLayer::newGame(MenuLayer* menuLayer, int choice) {
    if (menuLayer->getGame()->m_demoRecording)
        return;

    if (menuLayer->m_game->m_episodes.size() <= 1) {
        menuLayer->setCurrentMenu(MenuKind::SkillMenu);
    } else {
        menuLayer->setCurrentMenu(MenuKind::EpisodeMenu);
    }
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

MenuLayer::MenuLayer(Game* game)
    : m_game(game) {
    m_guiRenderer = std::make_unique<GUIRenderer>();
    auto mainMenu = std::make_unique<MainMenu>(m_guiRenderer.get(), this);
    if (WadManager::get()->getGameMode() == doom::commercial) {
        mainMenu->y += 8;
    }
    m_menus[(size_t)MenuKind::MainMenu] = std::move(mainMenu);
    m_menus[(size_t)MenuKind::EpisodeMenu] = std::make_unique<EpisodeMenu>(m_guiRenderer.get(), this);
    m_menus[(size_t)MenuKind::SkillMenu] = std::make_unique<SkillMenu>(m_guiRenderer.get(), this);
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

        if (skill.flags & SI_DEFAULT_SKILL)
            skillMenu->lastOn = i;

        skillMenu->menuitems.push_back(item);
    }

    if (skillMenu->lastOn >= m_game->m_skillInfos.size())
        skillMenu->lastOn = m_game->m_skillInfos.size() - 1;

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
;
}

void MenuLayer::update() {
    if (!m_toggleState)
        return;

    auto& input = App::get()->getInput();

    m_skullAnimationCounter -= App::get()->getDeltaTime();
    if (m_skullAnimationCounter <= 0) {
        m_whichSkull ^= 1;
        m_skullAnimationCounter = 8 * (1.f / 35.f);
    }

    if (!m_currentMenu)
        return;

    m_currentMenu->update();

    if (input.isKeyPressed(Key::Up)) {
        if (m_itemOn == 0) {
            m_itemOn = m_currentMenu->menuitems.size() - 1;
        } else {
            m_itemOn--;
        }
        m_game->startVoidSound(m_game->m_sfxMenu);
    }
    if (input.isKeyPressed(Key::Down)) {
        if (m_itemOn + 1 >= m_currentMenu->menuitems.size()) {
            m_itemOn = 0;
        } else {
            m_itemOn++;
        }
        m_game->startVoidSound(m_game->m_sfxMenu);
    }
    if (input.isKeyPressed(Key::Enter) && m_currentMenu->menuitems[m_itemOn].routine) {
        m_currentMenu->menuitems[m_itemOn].routine(this, m_itemOn);
        m_game->startVoidSound(m_game->m_sfxPistol);
    }
}

void MenuLayer::draw() {
    if (m_game->m_gameState == GS_DEMOSCREEN) {
        m_guiRenderer->drawTexture(0, 0, "TITLEPIC", true, 0, VPT_STRETCH);
    }

    if (!m_toggleState || !m_currentMenu)
        return;

    m_currentMenu->draw();

    // int lumps_missing;

    int x = m_currentMenu->x;
    int y = m_currentMenu->y;
    size_t max = m_currentMenu->menuitems.size();
    // lumps_missing = 0;

    // for (i = 0; i < max; i++)
    //     if (m_currentMenu->menuitems[i].status != -1 &&
    //         (!m_currentMenu->menuitems[i].name[0] || !W_LumpNameExists(m_currentMenu->menuitems[i].name)))
    //         ++lumps_missing;

    // if (!lumps_missing)
    for (size_t i = 0; i < max; i++) {
        if (m_currentMenu->menuitems[i].name[0])
            m_guiRenderer->drawTexture(
                x, y, m_currentMenu->menuitems[i].name, m_currentMenu->menuitems[i].color, false, VPT_STRETCH);

        y += LINEHEIGHT;
    }
    // else
    //     for (i = 0; i < max; i++) {
    //         const char* alttext = m_currentMenu->menuitems[i].alttext;

    //         if (alttext)
    //             M_WriteText(x, y + 8 - (M_StringHeight(alttext) / 2), alttext, m_currentMenu->menuitems[i].color);

    //         y += LINEHEIGHT;
    //     }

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

void MenuLayer::setCurrentMenu(MenuKind menu) {
    m_currentMenu = m_menus[(size_t)menu].get();
    m_itemOn = m_currentMenu->lastOn;
}