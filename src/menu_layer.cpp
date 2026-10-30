#include "menu_layer.hpp"
#include "doom/defs.hpp"
#include "doom/game.hpp"
#include "doom/strings.hpp"
#include "app.hpp"
#include "engine/render/stretch.hpp"
#include "menu.hpp"
#include "menu_item.hpp"
#include "utils.hpp"
#include "wad_manager.hpp"
#include "game_session.hpp"
#include "font.hpp"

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
    m_menus[(size_t)MenuKind::HudMenu] = std::make_unique<HudMenu>(m_guiRenderer.get(), this);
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
    Menu* next = m_menus[(size_t)menu].get();
    if (next && next != m_currentMenu) next->prevMenu = m_currentMenu;
    m_currentMenu = next;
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
            if (m_currentMenu) m_currentMenu->onOpen();
        }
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

void MenuLayer::drawDim() {
    m_guiRenderer->fillRect(0, 0, 320, 200, 0, VPT_STRETCH, 0.6f);
}

void MenuLayer::drawPanelFrame() {
    auto* menu = m_currentMenu;
    auto& font = Font::getHudFont();

    int px = menu->m_panelX;
    int py = menu->m_panelY;
    int pw = menu->m_panelWidth;

    int rows = menu->m_visibleItems > 0 ? menu->m_visibleItems : (int)menu->m_menuItems.size();
    int bodyH = rows * menu->m_rowHeight;
    int ph = 26 + bodyH + 18;

    m_guiRenderer->fillRect(px - 3, py - 3, pw + 6, ph + 6, 0, VPT_STRETCH);
    m_guiRenderer->fillRect(px - 1, py - 1, pw + 2, ph + 2, 204, VPT_STRETCH);
    m_guiRenderer->fillRect(px, py, pw, ph, 109, VPT_STRETCH, 0.92f);
    m_guiRenderer->fillRect(px, py, pw, 18, 200, VPT_STRETCH);
    m_guiRenderer->fillRect(px, py + 18, pw, 1, 0, VPT_STRETCH);
    m_guiRenderer->fillRect(px, py + ph - 14, pw, 1, 0, VPT_STRETCH);

    if (!menu->m_title.empty()) {
        utils::drawString(*m_guiRenderer,
                          px + pw / 2 - font.getStringWidth(menu->m_title) / 2,
                          py + 5,
                          VPT_STRETCH,
                          "\\c(FFFFFF)" + menu->m_title);
    }

    if (!menu->m_footer.empty()) {
        utils::drawString(*m_guiRenderer,
                          px + pw / 2 - font.getStringWidth(menu->m_footer) / 2,
                          py + ph - 11,
                          VPT_STRETCH,
                          "\\c(888888)" + menu->m_footer);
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

    drawDim();
    drawPanelFrame();

    int labelX = menu->m_panelX + 14;
    int valueRight = menu->m_panelX + menu->m_panelWidth - 14;

    int first = menu->m_scrollOffset;
    int last =
        menu->m_visibleItems == 0 ? (int)items.size() : std::min<int>(first + menu->m_visibleItems, (int)items.size());

    int y = menu->m_panelY + 26;

    for (int i = first; i < last; i++) {
        MenuItem* item = items[i].get();
        bool selected = (i == menu->getItemOn());

        if (selected) {
            m_guiRenderer->fillRect(
                menu->m_panelX + 4, y - 3, menu->m_panelWidth - 8, menu->m_rowHeight - 1, 197, VPT_STRETCH);
        }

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
                vx = valueRight - 96;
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

        if (!label.empty()) {
            int labelLimit = (isAction ? valueRight : vx - 6) - labelX;
            if (font.getStringWidth(label) > labelLimit) {
                while (label.size() > 1 && font.getStringWidth(label + "..") > labelLimit) {
                    label.pop_back();
                }
                label += "..";
            }
            std::string color = selected ? "\\c(FFFFFF)" : "\\c(CCCCCC)";
            utils::drawString(*m_guiRenderer, labelX, y, VPT_STRETCH, color + label);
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
        if (menu->m_scrollOffset > 0) {
            drawString(arrowX, menu->m_panelY + 22 + m_whichSkull, "^");
        }
        if (menu->m_scrollOffset + menu->m_visibleItems < (int)items.size()) {
            drawString(
                arrowX, menu->m_panelY + 26 + (menu->m_visibleItems - 1) * menu->m_rowHeight - m_whichSkull, "v");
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

    std::string color = item->m_interactable ? "\\c(6EFF69)" : "\\c(43A340)";

    if (item->m_drawBackground) {
        m_guiRenderer->drawTexture(x - 8, y + 7, "M_LSLEFT", false, VPT_STRETCH);
        int boxx = x;
        for (size_t j = 0; j < 24; j++) {
            m_guiRenderer->drawTexture(boxx, y + 7, "M_LSCNTR", false, VPT_STRETCH);
            boxx += 8;
        }
        m_guiRenderer->drawTexture(boxx, y + 7, "M_LSRGHT", false, VPT_STRETCH);
    }
    utils::drawString(*m_guiRenderer, x, y, VPT_STRETCH, color + item->m_text);

    if (item->m_selected) {
        int width = font.getStringWidth(item->m_text);
        utils::drawString(*m_guiRenderer, x + width, y, VPT_STRETCH, color + "_");
    }
}

void MenuLayer::visitor(MenuSlider* item, int x, int y, int) {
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

    float opos = x + 5 + (value / range * width);

    m_guiRenderer->drawTexture(opos, y, "M_THERMO", false, VPT_STRETCH);
}

void MenuLayer::visitor(MenuKeybind* item, int x, int y, int) {
    auto& font = Font::getHudFont();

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

    utils::drawString(*m_guiRenderer, x, y, VPT_STRETCH, "\\c(6EFF69)" + text);
}

void MenuLayer::visitor(MenuToggle* item, int x, int y, int) {
    auto& font = Font::getHudFont();

    utils::drawString(
        *m_guiRenderer, x, y, VPT_STRETCH, "\\c(6EFF69)" + (item->m_value ? item->m_trueText : item->m_falseText));
}

void MenuLayer::visitor(MenuSelection* item, int x, int y, int) {
    if (item->m_options.empty()) {
        utils::drawString(*m_guiRenderer, x, y, VPT_STRETCH, "\\c(43A340)None");
        return;
    }

    if (item->m_selected) {
        std::string text = "\\c(FFFF00)< " + item->m_options[item->m_tempIndex] + " >";
        utils::drawString(*m_guiRenderer, x, y, VPT_STRETCH, text);
    } else {
        std::string text = "\\c(6EFF69)" + item->m_options[item->m_selectedIndex];
        utils::drawString(*m_guiRenderer, x, y, VPT_STRETCH, text);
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