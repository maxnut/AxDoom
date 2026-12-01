#include "menu_layer.hpp"
#include "doom/defs.hpp"
#include "doom/game.hpp"
#include "doom/strings.hpp"
#include "app.hpp"
#include "engine/render/stretch.hpp"
#include "menu.hpp"
#include "menu_item.hpp"
#include "settings.hpp"
#include "utils.hpp"
#include "wad_manager.hpp"
#include "game_session.hpp"
#include "font.hpp"

#include <cmath>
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

    menuLayer->startMessage(endstring, quitResponse, true);
    menuLayer->m_currentMenu = nullptr;
}

void MenuLayer::quitResponse(MenuLayer* menuLayer, int choice) {
    if (choice) App::get()->exit();
}

void MenuLayer::selectSkill(MenuLayer* menuLayer, int choice) {
    Game* game = menuLayer->getGame();
    game->setGameSkill(choice);
    int map;
    int episode = menuLayer->m_chosenEpisode;
    if (game->m_episodes.empty()) {
        episode = map = 1;
    } else {
        map = game->m_episodes[episode].m_map->getMapNumber();
        episode = game->m_episodes[episode].m_map->getEpisode();
    }
    game->loadMap(episode, map, true, true);
    menuLayer->toggle(false);
}

void MenuLayer::selectEpisode(MenuLayer* menuLayer, int choice) {
    auto gamemode = WadManager::get()->getGameMode();
    auto* game = menuLayer->getGame();

    if (gamemode == shareware && choice && !game->m_episodes[choice].vanilla) {
        menuLayer->startMessage(s_SWSTRING, NULL, false); // Ty 03/27/98 - externalized
        return;
    }

    // Heretic shareware is different than Doom shareware in that it shows
    // the episode select, but will display a message when selecting
    // other episodes. This code shows that message and avoids a crash.
    //
    // if (game->isHeretic() && gamemode == shareware && choice && game->m_episodes[choice].vanilla) {
    //     menuLayer->startMessage(HERETIC_SWSTRING, NULL, false); // externalized
    //     return;
    // }

    menuLayer->m_chosenEpisode = choice;
    menuLayer->setCurrentMenu(MenuKind::SkillMenu);
}

void MenuLayer::saveGame(MenuLayer* menuLayer, int choice) {
    if (menuLayer->getGame()->m_gameState != GS_LEVEL || menuLayer->getGame()->m_demoRecording) return;
    menuLayer->setCurrentMenu(MenuKind::SaveMenu);
}

void MenuLayer::loadGame(MenuLayer* menuLayer, int choice) {
    if (menuLayer->getGame()->m_demoRecording) return;
    menuLayer->setCurrentMenu(MenuKind::LoadMenu);
}

void MenuLayer::readThis(MenuLayer* menuLayer, int choice) {
    menuLayer->setCurrentMenu(MenuKind::ReadDef1);
}

MenuLayer::MenuLayer(GameSession& gameSession)
    : m_gameSession(gameSession) {
    m_guiRenderer = std::make_unique<GUIRenderer>();
    auto mainMenu = std::make_unique<MainMenu>(m_guiRenderer.get(), this);
    auto readDef1 = std::make_unique<ReadDef1>(m_guiRenderer.get(), this);
    if (!getGame()->isRaven()) {
        auto gamemode = WadManager::get()->getGameMode();
        if (gamemode == doom::commercial) {
            mainMenu->y += 8;
            readDef1->m_routine = drawReadThis2;
            readDef1->x = 330;
            readDef1->y = 165;
        } else {
            if (getGame()->m_pwadHelp2Check || gamemode == shareware)
                readDef1->y = 15;
            else {
                readDef1->m_routine = drawReadThis2;
            }
        }
    }
    m_menus[(size_t)MenuKind::MainMenu] = std::move(mainMenu);
    m_menus[(size_t)MenuKind::EpisodeMenu] = std::make_unique<EpisodeMenu>(m_guiRenderer.get(), this);
    m_menus[(size_t)MenuKind::SkillMenu] = std::make_unique<SkillMenu>(m_guiRenderer.get(), this);
    m_menus[(size_t)MenuKind::SaveMenu] = std::make_unique<SaveMenu>(m_guiRenderer.get(), this);
    m_menus[(size_t)MenuKind::LoadMenu] = std::make_unique<LoadMenu>(m_guiRenderer.get(), this);
    m_menus[(size_t)MenuKind::OptionsMenu] = std::make_unique<OptionsMenu>(m_guiRenderer.get(), this);
    m_menus[(size_t)MenuKind::KeybindsMenu] = std::make_unique<KeybindsMenu>(m_guiRenderer.get(), this);
    m_menus[(size_t)MenuKind::KeybindsMovementMenu] =
        std::make_unique<KeybindCategoryMenu>(m_guiRenderer.get(), this, KeybindCategory::Movement);
    m_menus[(size_t)MenuKind::KeybindsWeaponsMenu] =
        std::make_unique<KeybindCategoryMenu>(m_guiRenderer.get(), this, KeybindCategory::Weapons);
    m_menus[(size_t)MenuKind::KeybindsAutomapMenu] =
        std::make_unique<KeybindCategoryMenu>(m_guiRenderer.get(), this, KeybindCategory::Automap);
    m_menus[(size_t)MenuKind::KeybindsGameMenu] =
        std::make_unique<KeybindCategoryMenu>(m_guiRenderer.get(), this, KeybindCategory::Game);
    m_menus[(size_t)MenuKind::KeybindsCheatsMenu] =
        std::make_unique<KeybindCategoryMenu>(m_guiRenderer.get(), this, KeybindCategory::Cheats);
    m_menus[(size_t)MenuKind::SoundMenu] = std::make_unique<SoundMenu>(m_guiRenderer.get(), this);
    m_menus[(size_t)MenuKind::DisplayMenu] = std::make_unique<DisplayMenu>(m_guiRenderer.get(), this);
    m_menus[(size_t)MenuKind::HudMenu] = std::make_unique<HudMenu>(m_guiRenderer.get(), this);
    m_menus[(size_t)MenuKind::GameplayMenu] = std::make_unique<GameplayMenu>(m_guiRenderer.get(), this);
    m_menus[(size_t)MenuKind::RewindMenu] = std::make_unique<RewindMenu>(m_guiRenderer.get(), this);
    m_menus[(size_t)MenuKind::CameraMenu] = std::make_unique<CameraMenu>(m_guiRenderer.get(), this);
    m_menus[(size_t)MenuKind::BehaviorMenu] = std::make_unique<BehaviorMenu>(m_guiRenderer.get(), this);
    m_menus[(size_t)MenuKind::ReadDef1] = std::move(readDef1);
    m_menus[(size_t)MenuKind::HudExHudMenu] = std::make_unique<HudExHudMenu>(m_guiRenderer.get(), this);
    m_menus[(size_t)MenuKind::HudAutomapMenu] = std::make_unique<HudAutomapMenu>(m_guiRenderer.get(), this);
}

void MenuLayer::onInit() {
    m_skullAnimationCounter = 8 * (1.f / 35.f);

    setCurrentMenu(MenuKind::MainMenu);
}

void MenuLayer::update(const FrameContext& ctx) {
    for (auto& event : ctx.input.getEvents()) {
        if (!std::holds_alternative<MouseButton>(event.m_button)) continue;
        MouseButton mouseButton = std::get<MouseButton>(event.m_button);

        if (m_toggleState && m_currentMenu && !m_currentMenu->mouseCallback(mouseButton, event.m_down)) {
            break;
        }
    }

    for (auto& event : ctx.input.getEvents()) {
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

    m_skullAnimationCounter -= ctx.dt;
    if (m_skullAnimationCounter <= 0) {
        m_whichSkull ^= 1;
        m_skullAnimationCounter = 8 * DOOM_DT;
    }

    m_animTime += (float)ctx.dt;

    if (m_currentMenu && m_currentMenu->m_panelStyle) {
        float targetY =
            (float)(m_currentMenu->m_panelY + 26 +
                    (m_currentMenu->getItemOn() - m_currentMenu->m_scrollOffset) * m_currentMenu->m_rowHeight);
        if (!m_highlightInit || !settings::get("hud.smooth_menu", false)) {
            m_highlightY = targetY;
            m_highlightInit = true;
        } else {
            m_highlightY += (targetY - m_highlightY) * std::min(1.f, (float)ctx.dt * 18.f);
        }
    }

    if (!m_currentMenu) return;

    m_currentMenu->update();
}

void MenuLayer::draw(const FrameContext& ctx) {
    drawMenus();
    m_guiRenderer->draw();
}

void MenuLayer::drawMenus() {
    if (m_gameSession.getGame()->m_gameState == GS_DEMOSCREEN) {
        m_guiRenderer->drawTexture(0, 0, "TITLEPIC", true, VPT_STRETCH);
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
            writeText(160 - font.getStringWidth(string) / 2, y, string);
            y += Font::getHudFont().m_lineHeight;
            if ((*p = c)) p++;
        }
        return;
    }

    if (!m_currentMenu) return;

    m_currentMenu->draw();
    drawNewItems();
}

void MenuLayer::toggle(bool state) {
    if (m_toggleState == state) {
        return;
    }
    m_toggleState = state;
    if (state) {
        m_highlightInit = false;
        if (m_currentMenu) m_currentMenu->onOpen();
        m_gameSession.pause(PauseReason::Menu);
    } else {
        m_gameSession.unpause(PauseReason::Menu);
    }
}

void MenuLayer::setCurrentMenu(MenuKind menu) {
    Menu* next = m_menus[(size_t)menu].get();
    if (next && next != m_currentMenu) next->prevMenu = m_currentMenu;
    m_currentMenu = next;
    m_highlightInit = false;
    if (m_currentMenu && m_toggleState) m_currentMenu->onOpen();
}

void MenuLayer::startMessage(const std::string& message, std::function<void(MenuLayer*, int)> routine, bool input) {
    m_messageLastMenu = m_currentMenu;
    m_message = message;
    m_messageRoutine = routine;
}

void MenuLayer::responder(Key key) {
    auto toggleMenu = [this](MenuKind menu) {
        if (getState() && m_currentMenu == m_menus[(int)menu].get()) {
            m_gameSession.getGame()->startVoidSound(m_gameSession.getGame()->m_sfxSwtchx);
            toggle(false);
        } else {
            m_gameSession.getGame()->startVoidSound(m_gameSession.getGame()->m_sfxSwtchn);
            setAndToggleMenu(menu);
        }
    };

    switch (key) {
    case Key::Escape:
        if (getState()) {
            m_gameSession.getGame()->startVoidSound(m_gameSession.getGame()->m_sfxSwtchx);
            toggle(false);
        } else {
            m_gameSession.getGame()->startVoidSound(m_gameSession.getGame()->m_sfxSwtchn);
            setAndToggleMenu(MenuKind::MainMenu);
        }
        break;
    case Key::Backspace:
        if (getState() && m_currentMenu && m_currentMenu->prevMenu) {
            m_gameSession.getGame()->startVoidSound(m_gameSession.getGame()->m_sfxSwtchx);
            m_currentMenu = m_currentMenu->prevMenu;
            m_highlightInit = false;
            if (m_currentMenu) m_currentMenu->onOpen();
        }
        break;
    case Key::F1:
        toggleMenu(MenuKind::ReadDef1);
        break;
    case Key::F2:
        toggleMenu(MenuKind::SaveMenu);
        break;
    case Key::F3:
        toggleMenu(MenuKind::LoadMenu);
        break;
    case Key::F4:
        toggleMenu(MenuKind::SoundMenu);
        break;
    case Key::F10:
        if (!getState()) {
            m_gameSession.getGame()->startVoidSound(m_gameSession.getGame()->m_sfxSwtchn);
            setAndToggleMenu(MenuKind::MainMenu);
        }
        quitGame(this, 0);
        break;
    default:
        break;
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
    if (m_currentMenu->m_panelStyle) {
        drawPanelItems();
        return;
    }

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
        int skullX =
            (x + SKULLXOFF) - Font::getHudFont().getPixelWidth(items[m_currentMenu->getItemOn()]->m_prefix) - 20;

        m_guiRenderer->drawTexture(skullX, skullY - 5, skullName[m_whichSkull], false, VPT_STRETCH);
    }

    if (m_currentMenu->m_visibleItems > 0) drawScrollIndicators();
}

void MenuLayer::drawScrollIndicators() {
    auto* menu = m_currentMenu;

    if (menu->m_visibleItems <= 0) return;

    if (menu->m_scrollOffset > 0) {
        writeText(menu->x, menu->y - LINEHEIGHT - m_whichSkull, "^");
    }

    if (menu->m_scrollOffset + menu->m_visibleItems < (int)menu->m_menuItems.size()) {
        writeText(menu->x, menu->y + menu->m_visibleItems * LINEHEIGHT + m_whichSkull, "v");
    }
}

void MenuLayer::drawTextShadowed(int x, int y, std::string_view str, std::string_view colorCode) {
    utils::drawString(*m_guiRenderer, x + 1, y + 1, VPT_STRETCH, "\\c(000000)" + std::string(str));
    utils::drawString(*m_guiRenderer, x, y, VPT_STRETCH, std::string(colorCode) + std::string(str));
}

void MenuLayer::drawPanelFrame() {
    auto* menu = m_currentMenu;

    int px = menu->m_panelX;
    int py = menu->m_panelY;
    int pw = menu->m_panelWidth;

    int rows = menu->m_visibleItems > 0 ? menu->m_visibleItems : (int)menu->m_menuItems.size();
    int bodyH = rows * menu->m_rowHeight;
    int ph = 26 + bodyH + 18;

    m_guiRenderer->fillRect(px - 3, py - 3, pw + 6, ph + 6, 0, VPT_STRETCH);
    m_guiRenderer->fillRect(px - 1, py - 1, pw + 2, ph + 2, 204, VPT_STRETCH);
    m_guiRenderer->fillRect(px, py, pw, ph, 109, VPT_STRETCH, 0.9f);

    m_guiRenderer->fillRect(px, py, pw, 18, 203, VPT_STRETCH);
    m_guiRenderer->fillRect(px, py, pw, 9, 200, VPT_STRETCH, 0.6f);
    m_guiRenderer->fillRect(px, py + 18, pw, 1, 0, VPT_STRETCH);
    m_guiRenderer->fillRect(px, py + ph - 14, pw, 1, 0, VPT_STRETCH);

    if (!menu->m_title.empty()) {
        drawTextShadowed(
            px + pw / 2 - Font::getHudFont().getStringWidth(menu->m_title) / 2, py + 5, menu->m_title, "\\c(FFFFFF)");
    }

    if (!menu->m_footer.empty()) {
        drawTextShadowed(px + pw / 2 - Font::getHudFont().getStringWidth(menu->m_footer) / 2,
                         py + ph - 11,
                         menu->m_footer,
                         "\\c(7FB8E0)");
    }
}

void MenuLayer::visitorValue(MenuItem* item, int x, int y, int i) {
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
    case MenuItem::Selection:
        visitor(cast<MenuSelection>(item), x, y, i);
        break;
    }
}

void MenuLayer::drawPanelItems() {
    auto* menu = m_currentMenu;
    auto& font = Font::getHudFont();
    auto& items = menu->m_menuItems;

    m_guiRenderer->fillRect(-200, -50, 720, 300, 0, VPT_STRETCH, 0.6f);
    drawPanelFrame();

    int labelX = menu->m_panelX + 14;
    int valueRight = menu->m_panelX + menu->m_panelWidth - 14;

    int first = menu->m_scrollOffset;
    int last =
        menu->m_visibleItems == 0 ? (int)items.size() : std::min<int>(first + menu->m_visibleItems, (int)items.size());

    if (!items.empty()) {
        float hy = m_highlightY;
        int hx = menu->m_panelX + 4;
        int hw = menu->m_panelWidth - 8;
        int hh = menu->m_rowHeight - 1;

        m_guiRenderer->fillRect(hx, hy - 3, hw, hh, 198, VPT_STRETCH, 0.9f);
        m_guiRenderer->fillRect(hx, hy - 3, hw, 2, 196, VPT_STRETCH, 0.7f);
        m_guiRenderer->fillRect(hx, hy - 3 + hh - 2, hw, 2, 204, VPT_STRETCH, 0.7f);
        m_guiRenderer->fillRect(hx, hy - 3, 2, hh, 207, VPT_STRETCH, 0.9f);
    }

    int y = menu->m_panelY + 26;

    for (int i = first; i < last; i++) {
        MenuItem* item = items[i].get();
        bool selected = (i == menu->getItemOn());

        bool isAction = item->getKind() == MenuItem::Action;

        int vx = valueRight;
        if (!isAction) {
            switch (item->getKind()) {
            case MenuItem::Toggle: {
                auto* t = cast<MenuToggle>(item);
                const std::string& s = t->m_value ? t->m_trueText : t->m_falseText;
                vx = valueRight - font.getStringWidth(s);
                break;
            }
            case MenuItem::Selection: {
                auto* s = cast<MenuSelection>(item);
                if (s->m_options.empty()) {
                    vx = valueRight - font.getStringWidth("None");
                } else if (s->m_selected) {
                    std::string txt = "< " + s->m_options[s->m_tempIndex] + " >";
                    vx = valueRight - font.getStringWidth(txt);
                } else {
                    vx = valueRight - font.getStringWidth(s->m_options[s->m_selectedIndex]);
                }
                break;
            }
            case MenuItem::Keybind: {
                vx = valueRight - 92;
                break;
            }
            case MenuItem::Slider: {
                vx = valueRight - 128;
                break;
            }
            case MenuItem::TextInput: {
                auto* ti = cast<MenuTextInput>(item);
                if (ti->m_drawBackground) {
                    vx = valueRight - (24 * 8 + 16);
                } else {
                    vx = valueRight - font.getStringWidth(ti->m_text) - (ti->m_selected ? 6 : 0);
                }
                break;
            }
            default:
                break;
            }
        }

        std::string label = item->m_prefix;
        if (label.empty() && isAction) {
            label = cast<MenuActionable>(item)->m_altText;
        }
        while (!label.empty() && (label.back() == ' ' || label.back() == ':')) label.pop_back();

        int drawLabelX = labelX;
        if (selected) {
            float bob = (0.5f + 0.5f * std::sin(m_animTime * 6.f)) * 3.f;
            drawTextShadowed(labelX - 4 - (int)bob, y, ">", "\\c(7FD4FF)");
            drawLabelX = labelX + 6;
        }

        if (!label.empty()) {
            int labelLimit = (isAction ? valueRight : vx - 6) - drawLabelX;
            if (font.getStringWidth(label) > labelLimit) {
                while (label.size() > 1 && font.getStringWidth(label + "..") > labelLimit) {
                    label.pop_back();
                }
                label += "..";
            }
            drawTextShadowed(drawLabelX, y, label, selected ? "\\c(FFFFFF)" : "\\c(AED6FF)");
        }

        if (isAction) {
            y += menu->m_rowHeight;
            continue;
        }

        visitorValue(item, vx, y, i);
        y += menu->m_rowHeight;
    }

    if (menu->m_visibleItems > 0) {
        int arrowX = valueRight - 4;
        float bob = (0.5f + 0.5f * std::sin(m_animTime * 5.f)) * 2.f;
        if (menu->m_scrollOffset > 0) {
            drawTextShadowed(arrowX, menu->m_panelY + 22 - (int)bob, "^", "\\c(7FD4FF)");
        }
        if (menu->m_scrollOffset + menu->m_visibleItems < (int)items.size()) {
            drawTextShadowed(arrowX,
                             menu->m_panelY + 26 + (menu->m_visibleItems - 1) * menu->m_rowHeight + (int)bob,
                             "v",
                             "\\c(7FD4FF)");
        }
    }
}

void MenuLayer::visitor(MenuItem* item, int x, int y, int i) {
    if (!item->m_prefix.empty()) {
        utils::drawString(
            *m_guiRenderer, x - Font::getHudFont().getPixelWidth(item->m_prefix) - 20, y, VPT_STRETCH, item->m_prefix);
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
    case MenuItem::Selection:
        visitor(cast<MenuSelection>(item), x, y, i);
        break;
    }
}

void MenuLayer::visitor(MenuActionable* item, int x, int y, int i) {
    if (item->m_picName.empty()) {
        utils::drawString(*m_guiRenderer, x, y, VPT_STRETCH, item->m_altText);
        return;
    }
    m_guiRenderer->drawTexture(x, y, item->m_picName, false, VPT_STRETCH);
}

void MenuLayer::visitor(MenuTextInput* item, int x, int y, int i) {
    auto& font = Font::getHudFont();

    if (item->m_drawBackground) {
        std::string color = item->m_interactable ? "\\c(6EFF69)" : "\\c(43A340)";
        m_guiRenderer->drawTexture(x - 8, y + 7, "M_LSLEFT", false, VPT_STRETCH);
        int boxx = x;
        for (size_t j = 0; j < 24; j++) {
            m_guiRenderer->drawTexture(boxx, y + 7, "M_LSCNTR", false, VPT_STRETCH);
            boxx += 8;
        }
        m_guiRenderer->drawTexture(boxx, y + 7, "M_LSRGHT", false, VPT_STRETCH);
        utils::drawString(*m_guiRenderer, x, y, VPT_STRETCH, color + item->m_text);
        if (item->m_selected) {
            int width = font.getStringWidth(item->m_text);
            utils::drawString(*m_guiRenderer, x + width, y, VPT_STRETCH, color + "_");
        }
        return;
    }

    int width = font.getStringWidth(item->m_text);
    std::string color = item->m_interactable ? "\\c(9BE0FF)" : "\\c(5C7A99)";
    drawTextShadowed(x, y, item->m_text, color);

    if (item->m_selected) {
        drawTextShadowed(x + width + 1, y, "_", "\\c(FFFFFF)");
    }
}

void MenuLayer::visitor(MenuSlider* item, int x, int y, int idx) {
    auto& font = Font::getHudFont();
    y -= 2;

    constexpr int NUM_TICKS = 10;

    int cx = x;
    m_guiRenderer->drawTexture(cx, y, "M_THERML", false, VPT_STRETCH);
    cx += 8;

    for (size_t i = 0; i < NUM_TICKS; i++) {
        m_guiRenderer->drawTexture(cx, y, "M_THERMM", false, VPT_STRETCH);
        cx += 8;
    }

    m_guiRenderer->drawTexture(cx, y, "M_THERMR", false, VPT_STRETCH);

    float width = (cx - x) - 10;
    float range = item->m_max - item->m_min;
    float value = std::clamp(float(item->m_value - item->m_min), 0.f, range);
    float frac = range > 0 ? value / range : 0.f;

    float opos = x + 5 + (frac * width);

    m_guiRenderer->drawTexture(opos, y, "M_THERMO", false, VPT_STRETCH);

    switch (item->m_style) {
    case MenuSlider::Percent: {
        std::string num = std::to_string((int)std::lround(frac * 100.f)) + "%";
        drawTextShadowed(cx + 12, y + 2, num, "\\c(AED6FF)");
        break;
    }
    case MenuSlider::Value: {
        std::string num = std::format("{:g}", value);
        drawTextShadowed(cx + 12, y + 2, num, "\\c(AED6FF)");
        break;
    }
    case MenuSlider::Input:
        if (item->m_input.m_selected) {
            visitor(&item->m_input, cx + 12, y + 2, idx);
        } else {
            drawTextShadowed(cx + 12, y + 2, item->formatValue(), "\\c(AED6FF)");
        }
        break;
    case MenuSlider::None:
        break;
    }
}

void MenuLayer::visitor(MenuKeybind* item, int x, int y, int) {
    std::string text;

    if (item->m_waitingForInput) {
        text = "<PRESS KEY>";
    } else if (!item->m_bindings.empty()) {
        for (auto bind : item->m_bindings) {
            if (std::holds_alternative<Key>(bind)) {
                int displayKeyIndex = utils::keyToImGuiKey(std::get<Key>(bind));
                if (displayKeyIndex < 0) displayKeyIndex = 0;
                text += ImGui::GetKeyName((ImGuiKey)displayKeyIndex);
            } else if (std::holds_alternative<MouseButton>(bind)) {
                text += "Mouse" + std::to_string((int)std::get<MouseButton>(bind));
            }
            text += ", ";
        }
        text.pop_back();
        text.pop_back();
    } else {
        text = "None";
    }

    std::string c =
        item->m_waitingForInput ? "\\c(FFFFFF)" : (item->m_bindings.empty() ? "\\c(6688AA)" : "\\c(9BE0FF)");
    drawTextShadowed(x, y, text, c);
}

void MenuLayer::visitor(MenuToggle* item, int x, int y, int) {
    const std::string& s = item->m_value ? item->m_trueText : item->m_falseText;
    drawTextShadowed(x, y, s, item->m_value ? "\\c(9BE0FF)" : "\\c(FFC9C0)");
}

void MenuLayer::visitor(MenuSelection* item, int x, int y, int) {
    auto& font = Font::getHudFont();
    if (item->m_options.empty()) {
        drawTextShadowed(x, y, "None", "\\c(6688AA)");
        return;
    }

    if (item->m_selected) {
        float bob = (0.5f + 0.5f * std::sin(m_animTime * 7.f)) * 2.f;
        const std::string& opt = item->m_options[item->m_tempIndex];
        int w = font.getStringWidth(opt);
        drawTextShadowed(x - (int)bob, y, "<", "\\c(7FD4FF)");
        drawTextShadowed(x + 8, y, opt, "\\c(FFFFA0)");
        drawTextShadowed(x + 10 + w + (int)bob, y, ">", "\\c(7FD4FF)");
    } else {
        drawTextShadowed(x, y, item->m_options[item->m_selectedIndex], "\\c(AED6FF)");
    }
}

doom::Game* MenuLayer::getGame() {
    return m_gameSession.getGame();
}

void MenuLayer::drawTabs(const char** pages, int page, int m, int y) {
    auto& font = Font::getHudFont();

    int x = 0;
    int w = 0;
    int i = 0;
    int start_i = 0;
    int end_i = m - 1;
    int s = (m / 2); // halfway point

    int cr_tab = 0;
    int cr_tab_highlight = 8;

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
        w = font.getPixelWidth(pages[i]);
        x += w + 6;
    }
    x = (320 - x) / 2;

    if (start_i > 0) drawString(x - font.getPixelWidth("<-") - 2, y, "<-");
    if (pages[i] != NULL) drawString(320 - x + 2, y, "->");

    for (i = start_i; (i <= end_i && pages[i] != NULL); i++) {
        drawString(x, y, pages[i]);

        w = font.getPixelWidth(pages[i]);
        x += w + 6;
    }
}

void MenuLayer::drawString(int cx, int cy, std::string_view string) {
    auto& font = Font::getHudFont();

    int spacing = -1;

    for (char c : string) {
        c = toupper(c) - HU_FONTSTART;
        if (c < 0 || c > HU_FONTSIZE) {
            cx += font.m_spaceWidth;
            continue;
        }
        int w = font.m_textures[c].m_patch->m_width;
        if (cx + w > 320) break;

        // V_DrawpatchTranslated() will draw the string in the
        // desired color, colrngs[color]

        // CPhipps - patch drawing updated
        m_guiRenderer->drawTexture(cx, cy, font.m_textures[c], false, PatchTranslation(VPT_STRETCH | VPT_TRANS));
        // The screen is cramped, so trim one unit from each
        // character so they butt up against each other.
        // cx += w + g_menu_font_spacing;
        cx += w + spacing;
    }
}

void MenuLayer::drawStringCentered(int cx, int cy, std::string_view string) {
    drawString(cx - Font::getHudFont().getPixelWidth(string) / 2, cy, string);
}

void MenuLayer::writeText(int x, int y, std::string_view string) {
    auto& font = Font::getHudFont();

    int cx = x;
    int cy = y;

    int flags = VPT_STRETCH;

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

        int w = font.m_textures[c].m_patch->m_width;
        if (cx + w > 320) break;
        // proff/nicolas 09/20/98 -- changed for hi-res
        // CPhipps - patch drawing updated
        m_guiRenderer->drawTexture(cx, cy, font.m_textures[c], false, PatchTranslation(flags));
        cx += w;
    }
}