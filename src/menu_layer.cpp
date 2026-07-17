#include "menu_layer.hpp"
#include "doom/defs.hpp"
#include "doom/game.hpp"
#include "doom/strings.hpp"
#include "app.hpp"
#include "menu.hpp"
#include "menu_item.hpp"
#include "stretch.hpp"
#include "utils.hpp"
#include "wad_manager.hpp"
#include "color_range.hpp"
#include "game_session.hpp"

#include <cstring>
#include <format>
#include <random>
#include <variant>

using namespace doom;

void MenuLayer::newGame(MenuLayer* menuLayer, int choice) {
    if (menuLayer->getGame()->m_demoRecording) return;

    if (menuLayer->getGame()->m_episodes.size() <= 1) {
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
    if (choice) App::get()->exit();
}

void MenuLayer::selectSkill(MenuLayer* menuLayer, int choice) {
    Game* game = menuLayer->getGame();
    game->m_skillInfo = &game->m_skillInfos[choice];
    int map;
    int episode = menuLayer->m_chosenEpisode;
    if (game->m_episodes.empty()) {
        episode = map = 1;
    } else {
        map = game->m_episodes[episode].m_map->getMapNumber();
        episode = game->m_episodes[episode].m_map->getEpisode();
    }
    menuLayer->getGameSession().loadMap(episode, map, true);
    menuLayer->toggle(false);
}

void MenuLayer::selectEpisode(MenuLayer* menuLayer, int choice) {
    menuLayer->m_chosenEpisode = choice;
    menuLayer->setCurrentMenu(MenuKind::SkillMenu);
}

void MenuLayer::saveGame(MenuLayer* menuLayer, int choice) {
    if (menuLayer->getGame()->m_gameState != GS_LEVEL) return;
    menuLayer->setCurrentMenu(MenuKind::SaveMenu);
}

void MenuLayer::loadGame(MenuLayer* menuLayer, int choice) {
    menuLayer->setCurrentMenu(MenuKind::LoadMenu);
}

MenuLayer::MenuLayer(GameSession& gameSession)
    : m_gameSession(gameSession) {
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
    m_menus[(size_t)MenuKind::OptionsMenu] = std::make_unique<OptionsMenu>(m_guiRenderer.get(), this);
    m_menus[(size_t)MenuKind::KeybindsMenu] = std::make_unique<KeybindsMenu>(m_guiRenderer.get(), this);
    m_menus[(size_t)MenuKind::SoundMenu] = std::make_unique<SoundMenu>(m_guiRenderer.get(), this);
    m_menus[(size_t)MenuKind::DisplayMenu] = std::make_unique<DisplayMenu>(m_guiRenderer.get(), this);
}

void MenuLayer::onInit() {
    m_skullAnimationCounter = 8 * (1.f / 35.f);

    setCurrentMenu(MenuKind::MainMenu);
}

void MenuLayer::update() {
    for (auto& event : App::get()->getInput().getEvents()) {
        if (!std::holds_alternative<MouseButton>(event.m_button)) continue;
        MouseButton mouseButton = std::get<MouseButton>(event.m_button);

        if (m_toggleState && m_currentMenu && !m_currentMenu->mouseCallback(mouseButton, event.m_down)) {
            break;
        }
    }

    for (auto& event : App::get()->getInput().getEvents()) {
        if (!std::holds_alternative<Key>(event.m_button)) continue;
        Key key = std::get<Key>(event.m_button);

        if (m_toggleState && m_currentMenu && !m_currentMenu->keyCallback(key, event.m_down)) {
            break;
        }

        if (event.m_down) {
            if (m_message.empty()) {
                responder(key);
            } else {
                messageResponder(key);
            }
        }
    }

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
    drawMenus();
    m_guiRenderer->draw();
}

void MenuLayer::drawMenus() {
    if (m_gameSession.getGame()->m_gameState == GS_DEMOSCREEN) {
        m_guiRenderer->drawTexture(0, 0, "TITLEPIC", true, 0, VPT_STRETCH);
    }

    if (!m_toggleState) return;

    auto& font = Font::getHudFont();

    if (!m_message.empty()) {
        std::string ms = m_message;
        char* p = ms.data();

        int y = 100 - font.getStringHeight(m_message) / 2;
        while (*p) {
            char *string = p, c;
            while ((c = *p) && *p != '\n') p++;
            *p = 0;
            m_guiRenderer->writeText(160 - font.getStringWidth(string) / 2, y, string, 0, font);
            y += Font::getHudFont().m_lineHeight;
            if ((*p = c)) p++;
        }
        return;
    }

    if (!m_currentMenu) return;

    drawNewItems();

    m_currentMenu->draw();
}

void MenuLayer::toggle(bool state) {
    if (m_toggleState == state) {
        return;
    }
    m_toggleState = state;
    if (state) {
        if (m_currentMenu) m_currentMenu->onOpen();
        m_gameSession.pause(PauseReason::Menu);
    } else {
        m_gameSession.unpause(PauseReason::Menu);
    }
}

void MenuLayer::setCurrentMenu(MenuKind menu) {
    m_currentMenu = m_menus[(size_t)menu].get();
    if (m_currentMenu && m_toggleState) m_currentMenu->onOpen();
}

void MenuLayer::startMessage(const std::string& message, std::function<void(MenuLayer*, int)> routine, bool input) {
    m_messageLastMenu = m_currentMenu;
    m_message = message;
    m_messageRoutine = routine;
}

void MenuLayer::responder(Key key) {
    if (key == Key::Escape) {
        if (getState()) {
            m_gameSession.getGame()->startVoidSound(m_gameSession.getGame()->m_sfxSwtchx);
            toggle(false);
        } else {
            m_gameSession.getGame()->startVoidSound(m_gameSession.getGame()->m_sfxSwtchn);
            setAndToggleMenu(MenuKind::MainMenu);
        }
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
    m_gameSession.getGame()->startVoidSound(m_gameSession.getGame()->m_sfxSwtchx);
}

void MenuLayer::clearSaveFile(int idx, int page) {
    std::filesystem::path path = utils::getWadDirectory(utils::AppDirectory::Data);

    int search = idx + (page * (load_end + 1));

    for (auto& file : std::filesystem::directory_iterator(path)) {
        std::string name = file.path().filename().stem().string();
        std::string_view sv = name;
        auto it = sv.find_first_of('_');
        if (it == std::string::npos) continue;
        std::string_view num = sv.substr(0, it);
        int index;
        auto res = std::from_chars(num.data(), num.data() + num.size(), index);
        if (res.ec != std::errc()) continue;

        if (index == search) {
            std::filesystem::remove(file);
        }
    }
}

void MenuLayer::drawNewItems() {
    int x = m_currentMenu->x;
    int y = m_currentMenu->y;

    auto& items = m_currentMenu->m_menuItems;

    int first = m_currentMenu->m_scrollOffset;
    int last = m_currentMenu->m_visibleItems == 0 ? items.size()
                                                  : std::min<int>(first + m_currentMenu->m_visibleItems, items.size());

    for (int i = first; i < last; i++) {
        visitor(items[i].get(), x, y, i);
        y += LINEHEIGHT;
    }

    if (!items.empty()) {
        int skullY = m_currentMenu->y + (m_currentMenu->getItemOn() - first) * LINEHEIGHT;

        m_guiRenderer->drawTexture(x + SKULLXOFF, skullY - 5, skullName[m_whichSkull], false, 0, VPT_STRETCH);
    }

    if (m_currentMenu->m_visibleItems > 0) drawScrollIndicators();
}

void MenuLayer::drawScrollIndicators() {
    auto* menu = m_currentMenu;

    if (menu->m_visibleItems <= 0) return;

    if (menu->m_scrollOffset > 0) {
        m_guiRenderer->writeText(menu->x, menu->y - LINEHEIGHT - m_whichSkull, "^", CR_DEFAULT, Font::getHudFont());
    }

    if (menu->m_scrollOffset + menu->m_visibleItems < (int)menu->m_menuItems.size()) {
        m_guiRenderer->writeText(
            menu->x, menu->y + menu->m_visibleItems * LINEHEIGHT + m_whichSkull, "v", CR_DEFAULT, Font::getHudFont());
    }
}

void MenuLayer::visitor(MenuItem* item, int x, int y, int i) {
    if (!item->m_prefix.empty()) {
        m_guiRenderer->writeText(x, y, item->m_prefix, CR_DEFAULT, Font::getHudFont());
        x += Font::getHudFont().getPixelWidth(item->m_prefix) + 20;
    }
    switch (item->getKind()) {
    case MenuItem::Action:
        visitor(cast<MenuActionable>(item), x, y, i);
        break;
    case MenuItem::TextInput:
        visitor(cast<MenuTextInput>(item), x, y, i);
        break;
    case MenuItem::Slider:
        visitor(cast<MenuSlider>(item), x, y, i);
        break;
    case MenuItem::Keybind:
        visitor(cast<MenuKeybind>(item), x, y, i);
        break;
    case MenuItem::Toggle:
        visitor(cast<MenuToggle>(item), x, y, i);
        break;
    }
}

void MenuLayer::visitor(MenuActionable* item, int x, int y, int i) {
    if (item->m_picName.empty()) {
        m_guiRenderer->writeText(x, y, item->m_altText, CR_DEFAULT, Font::getHudFont());
        return;
    }
    m_guiRenderer->drawTexture(x, y, item->m_picName, false, 0, VPT_STRETCH);
}

void MenuLayer::visitor(MenuTextInput* item, int x, int y, int i) {
    auto& font = Font::getHudFont();
    if (item->m_drawBackground) {
        m_guiRenderer->drawTexture(x - 8, y + 7, "M_LSLEFT", false, CR_DEFAULT, VPT_STRETCH);
        int boxx = x;
        for (size_t j = 0; j < 24; j++) {
            m_guiRenderer->drawTexture(boxx, y + 7, "M_LSCNTR", false, CR_DEFAULT, VPT_STRETCH);
            boxx += 8;
        }
        m_guiRenderer->drawTexture(boxx, y + 7, "M_LSRGHT", false, CR_DEFAULT, VPT_STRETCH);
    }
    m_guiRenderer->writeText(x, y, item->m_text, CR_DEFAULT, font);

    if (item->m_selected) {
        int width = font.getStringWidth(item->m_text);
        m_guiRenderer->writeText(x + width, y, "_", CR_DEFAULT, font);
    }
}

void MenuLayer::visitor(MenuSlider* item, int x, int y, int) {
    auto& font = Font::getHudFont();

    constexpr int NUM_TICKS = 10;

    int range = item->m_max - item->m_min;
    int value = std::clamp(item->m_value - item->m_min, 0, range);

    int filled = (value * NUM_TICKS) / range;

    if (value != 0 && filled == 0) filled = 1;

    std::string bar;

    for (int i = 0; i < NUM_TICKS; i++) bar += i < filled ? '#' : '-';

    m_guiRenderer->writeText(x, y, "< " + bar + " >", CR_DEFAULT, font);
}

void MenuLayer::visitor(MenuKeybind* item, int x, int y, int) {
    auto& font = Font::getHudFont();

    std::string text;

    if (item->m_waitingForInput) {
        text = "<PRESS KEY>";
    } else if (std::holds_alternative<Key>(item->m_binding)) {
        int displayKeyIndex = Input::keyToImGuiKey(std::get<Key>(item->m_binding));
        if (displayKeyIndex < 0) displayKeyIndex = 0;
        text = ImGui::GetKeyName((ImGuiKey)displayKeyIndex);
    } else if (std::holds_alternative<MouseButton>(item->m_binding)) {
        text = "Mouse" + std::to_string((int)std::get<MouseButton>(item->m_binding));
    } else {
        text = "None";
    }

    int cr = CR_DEFAULT;
    if (item->m_waitingForInput) {
        cr = m_whichSkull ? 10 : CR_DEFAULT;
    }

    m_guiRenderer->writeText(x, y, text, cr, font);
}

void MenuLayer::visitor(MenuToggle* item, int x, int y, int) {
    auto& font = Font::getHudFont();

    m_guiRenderer->writeText(
        x, y, item->m_value ? item->m_trueText : item->m_falseText, item->m_value ? CR_DEFAULT : 10, font);
}

doom::Game* MenuLayer::getGame() {
    return m_gameSession.getGame();
}