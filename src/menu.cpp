#include "menu.hpp"
#include "doom/save_deserializer.hpp"
#include "doom/save_serializer.hpp"
#include "engine/core/input.hpp"
#include "menu_layer.hpp"
#include "doom/game.hpp"
#include "utils.hpp"
#include <cctype>
#include <charconv>
#include <filesystem>
#include <system_error>

using namespace doom;

bool Menu::keyCallback(Key key, bool down) {
    Game* game = m_menuLayer->getGame();

    if (down) {
        if (key == Key::Up) {
            if (m_itemOn == 0) {
                m_itemOn = m_menuItems.size() - 1;
            } else {
                m_itemOn--;
            }
            game->startVoidSound(game->m_sfxMenu);
            return true;
        } else if (key == Key::Down) {
            if (m_itemOn + 1 >= m_menuItems.size()) {
                m_itemOn = 0;
            } else {
                m_itemOn++;
            }
            game->startVoidSound(game->m_sfxMenu);
            return true;
        }
    }

    if (!m_menuItems[m_itemOn]->keyCallback(key, down, m_itemOn, m_menuLayer)) {
        return false;
    }
    return true;
}

bool MenuActionable::keyCallback(Key key, bool down, short item, MenuLayer* layer) {
    if (key == Key::Enter && down) {
        if (m_routine) m_routine(layer, item);
        layer->getGame()->startVoidSound(layer->getGame()->m_sfxPistol);
        return false;
    }
    return true;
}

bool MenuTextInput::keyCallback(Key key, bool down, short item, MenuLayer* layer) {
    if (!down) return true;

    if (key == Key::Enter) {
        if (m_interactable) {
            if (m_selected) {
                m_onStopEditing(m_text);
                m_selected = false;
            } else {
                m_selected = true;
                if (m_onSelected) m_onSelected(item, m_text);
            }
            return false;
        } else if (m_onSelected) {
            m_onSelected(item, m_text);
            return false;
        }
    } else if (m_selected) {
        if (key == Key::Escape) {
            if (m_onStopEditing) m_onStopEditing(std::nullopt);
            m_selected = false;
            return false;
        } else if (key == Key::Backspace && !m_text.empty()) {
            m_text.pop_back();
            return false;
        }
    }

    if (!m_selected) return true;

    if (key >= Key::Zero && key <= Key::Z && m_text.length() <= 23) {
        m_text += std::tolower((char)key);
    }
    return false;
}

constexpr int LOADGRAPHIC_Y = 8;

constexpr int save_page_limit = 17;
const char* saves_pages[] = {
    "Q", "1", "2", "3", "4", "5", "6", "7", "8", "9", "10", "11", "12", "13", "14", "15", "16", NULL};

MainMenu::MainMenu(GUIRenderer* renderer, MenuLayer* menuLayer)
    : Menu(renderer, menuLayer, MenuKind::MainMenu) {
    m_menuItems.push_back(std::make_unique<MenuActionable>("M_NGAME", "NEW GAME", MenuLayer::newGame));
    m_menuItems.push_back(std::make_unique<MenuActionable>("M_OPTION", "OPTIONS", nullptr));
    m_menuItems.push_back(std::make_unique<MenuActionable>("M_LOADG", "LOAD GAME", MenuLayer::loadGame));
    m_menuItems.push_back(std::make_unique<MenuActionable>("M_SAVEG", "SAVE GAME", MenuLayer::saveGame));
    m_menuItems.push_back(std::make_unique<MenuActionable>("M_RDTHIS", "READ THIS", nullptr));
    m_menuItems.push_back(std::make_unique<MenuActionable>("M_QUITG", "QUIT GAME", MenuLayer::quitGame));

    x = 97;
    y = 64;

    Game* game = menuLayer->getGame();

    if (!game->isRaven()) {
        if (WadManager::get()->getGameMode() == commercial) {
            y += 8;
            // if (!extended_help_count) {
            m_menuItems[4] = std::move(m_menuItems[5]);
            m_menuItems.resize(5);
            // }
        }
    }
}

void MainMenu::draw() {
    m_renderer->drawTexture(94, 2, "M_DOOM", 0, false, VPT_STRETCH);
}

EpisodeMenu::EpisodeMenu(GUIRenderer* renderer, MenuLayer* menuLayer)
    : Menu(renderer, menuLayer, MenuKind::MainMenu) {
    x = 48;
    y = 63;

    Game* game = menuLayer->getGame();

    for (auto& episode : game->m_episodes) {
        auto item = std::make_unique<MenuActionable>();
        if (!episode.pic_name.empty()) {
            item->m_picName = episode.pic_name;
        }
        item->m_altText = episode.name;
        item->m_routine = MenuLayer::selectEpisode;
        m_menuItems.push_back(std::move(item));
    }

    if (!game->isRaven()) {
        if (m_menuItems.size() <= 4) {
            y = 63;
        } else {
            y = 63 - (m_menuItems.size() - 4) * (LINEHEIGHT / 2);
        }
    }
}

void EpisodeMenu::draw() {
    m_renderer->drawTexture(54, y - 25, "M_EPISOD", 0, false, VPT_STRETCH);
}

SkillMenu::SkillMenu(GUIRenderer* renderer, MenuLayer* menuLayer)
    : Menu(renderer, menuLayer, MenuKind::MainMenu) {
    x = 48;
    y = 63;
    m_itemOn = 3;
    for (size_t i = 0; i < menuLayer->getGame()->m_skillInfos.size(); i++) {
        auto& skill = menuLayer->getGame()->m_skillInfos[i];

        auto item = std::make_unique<MenuActionable>();
        if (skill.pic_name) {
            item->m_picName = skill.pic_name;
        }
        item->m_altText = skill.name;

        item->m_routine = MenuLayer::selectSkill;

        if (skill.flags & SI_DEFAULT_SKILL) m_itemOn = i;
        m_menuItems.push_back(std::move(item));
    }

    if (m_itemOn >= menuLayer->getGame()->m_skillInfos.size()) m_itemOn = menuLayer->getGame()->m_skillInfos.size() - 1;
}

void SkillMenu::draw() {
    m_renderer->drawTexture(96, 14, "M_NEWG", 0, false, VPT_STRETCH);
    m_renderer->drawTexture(54, 38, "M_SKILL", 0, false, VPT_STRETCH);
}

static void readSaveStrings(std::vector<std::unique_ptr<MenuItem>>& items, int page) {
    for (auto& item : items) {
        cast<MenuTextInput>(item.get())->m_text.clear();
    }

    std::filesystem::path path = utils::getWadDirectory(utils::AppDirectory::Data);

    if (!std::filesystem::exists(path)) {
        std::filesystem::create_directories(path);
    }

    int start = page * (load_count), end = start + (load_count);
    for (auto& file : std::filesystem::directory_iterator(path)) {
        std::string name = file.path().filename().stem().string();
        std::string_view sv = name;
        auto it = sv.find_first_of('_');
        if (it == std::string::npos) continue;
        std::string_view num = sv.substr(0, it);
        sv.remove_prefix(it + 1);
        int index;
        auto res = std::from_chars(num.data(), num.data() + num.size(), index);
        if (res.ec != std::errc()) continue;
        if (index < start || index > end) continue;

        int itemIndex = index % (load_count);

        cast<MenuTextInput>(items[itemIndex].get())->m_text = sv;
    }
}

SaveMenu::SaveMenu(GUIRenderer* renderer, MenuLayer* menuLayer)
    : Menu(renderer, menuLayer, MenuKind::SaveMenu) {
    m_currentPage = 0;

    for (size_t i = 0; i < load_end; i++) {
        auto item = std::make_unique<MenuTextInput>();
        item->m_text = "";
        item->m_onStopEditing = [&, i](std::optional<std::string> opt) {
            if (!opt) return;
            m_menuLayer->clearSaveFile(i, m_currentPage);
            std::filesystem::path path = utils::getWadDirectory(utils::AppDirectory::Data);
            if (!std::filesystem::exists(path)) {
                std::filesystem::create_directories(path);
            }
            SaveSerializer serializer(m_menuLayer->getGame());
            serializer.serialize(utils::saveFilePath(opt.value(), i, m_currentPage, load_count));
            m_menuLayer->toggle(false);
        };
        m_menuItems.push_back(std::move(item));
    }

    readSaveStrings(m_menuItems, 0);

    x = 80;
    y = 34;
}

bool SaveMenu::keyCallback(Key key, bool down) {
    if (!down) return Menu::keyCallback(key, down);

    if (m_wantsDelete) {
        if (key == Key::Y) {
            m_menuLayer->clearSaveFile(m_itemOn, m_currentPage);
            item<MenuTextInput>(m_itemOn)->m_text.clear();
            m_wantsDelete = false;
        } else if (key == Key::N) {
            m_wantsDelete = false;
        }
        return false;
    }

    if (key == Key::Delete && !item<MenuTextInput>(m_itemOn)->m_text.empty()) {
        m_wantsDelete = true;
        return false;
    }

    int diff = 0;

    if (key == Key::Left)
        diff = -1;
    else if (key == Key::Right)
        diff = 1;

    if (diff != 0) {
        m_menuLayer->getGame()->startVoidSound(m_menuLayer->getGame()->m_sfxMenu);

        m_currentPage += diff;
        if (m_currentPage < 0)
            m_currentPage = save_page_limit - 1;
        else if (m_currentPage >= save_page_limit)
            m_currentPage = 0;

        readSaveStrings(m_menuItems, 0);
    }

    if (!m_menuItems[m_itemOn]->keyCallback(key, down, m_itemOn, m_menuLayer)) {
        return false;
    }

    return Menu::keyCallback(key, down);
}

constexpr int VERIFYBOXXORG = 66;
constexpr int VERIFYBOXYORG = 88;

void SaveMenu::draw() {
    int i;
    auto& font = Font::getHudFont();

    // current_save_page = current_page;
    // current_save_item = itemOn;

    // if (raven)
    //     return MN_DrawSave();

    //jff 3/15/98 use symbolic load position
    // CPhipps - patch drawing updated
    m_renderer->drawTexture(72, LOADGRAPHIC_Y, "M_SAVEG", false, CR_DEFAULT, VPT_STRETCH);

    m_renderer->drawTabs(saves_pages, m_currentPage, 5, 145, font);

    if (m_wantsDelete) {
        m_renderer->drawTexture(VERIFYBOXXORG, VERIFYBOXYORG, "M_VBOX", false, CR_DEFAULT, VPT_STRETCH);

        if (m_menuLayer->getSkull()) {
            m_renderer->drawString(VERIFYBOXXORG + 8, VERIFYBOXYORG + 8, CR_DEFAULT, "Delete savegame? (Y or N)", font);
        }
    }
}

void SaveMenu::onOpen() {
    readSaveStrings(m_menuItems, 0);
}

LoadMenu::LoadMenu(GUIRenderer* renderer, MenuLayer* menuLayer)
    : Menu(renderer, menuLayer, MenuKind::LoadMenu) {
    x = 80;
    y = 34;

    m_currentPage = 0;

    for (size_t i = 0; i < load_end; i++) {
        auto item = std::make_unique<MenuTextInput>();
        item->m_onSelected = [&](int i, std::string str) {
            if(str.empty()) return;
            m_menuLayer->getGameSession().loadFromSave(utils::saveFilePath(str, i, m_currentPage, load_count));
            m_menuLayer->toggle(false);
        };
        item->m_interactable = false;
        m_menuItems.push_back(std::move(item));
    }
    readSaveStrings(m_menuItems, 0);
}

bool LoadMenu::keyCallback(Key key, bool down) {
    if (!down) return Menu::keyCallback(key, down);

    if (m_wantsDelete) {
        if (key == Key::Y) {
            m_menuLayer->clearSaveFile(m_itemOn, m_currentPage);
            item<MenuTextInput>(m_itemOn)->m_text.clear();
            m_wantsDelete = false;
        } else if (key == Key::N) {
            m_wantsDelete = false;
        }
        return false;
    }

    if (key == Key::Delete && !item<MenuTextInput>(m_itemOn)->m_text.empty()) {
        m_wantsDelete = true;
        return false;
    }

    int diff = 0;

    if (key == Key::Left)
        diff = -1;
    else if (key == Key::Right)
        diff = 1;

    if (diff != 0) {
        m_menuLayer->getGame()->startVoidSound(m_menuLayer->getGame()->m_sfxMenu);

        m_currentPage += diff;
        if (m_currentPage < 0)
            m_currentPage = save_page_limit - 1;
        else if (m_currentPage >= save_page_limit)
            m_currentPage = 0;

        readSaveStrings(m_menuItems, 0);
    }
    return Menu::keyCallback(key, down);
}

void LoadMenu::draw() {
    auto& font = Font::getHudFont();

    m_renderer->drawTexture(72, LOADGRAPHIC_Y, "M_LOADG", false, CR_DEFAULT, VPT_STRETCH);

    m_renderer->drawTabs(saves_pages, m_currentPage, 5, 145, font);

    if (m_wantsDelete) {
        m_renderer->drawTexture(VERIFYBOXXORG, VERIFYBOXYORG, "M_VBOX", false, CR_DEFAULT, VPT_STRETCH);

        if (m_menuLayer->getSkull()) {
            m_renderer->drawString(VERIFYBOXXORG + 8, VERIFYBOXYORG + 8, CR_DEFAULT, "Delete savegame? (Y or N)", font);
        }
    }
}

void LoadMenu::onOpen() {
    readSaveStrings(m_menuItems, 0);
}