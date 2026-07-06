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
    if (!down) return true;

    Game* game = m_menuLayer->getGame();
    if (key == Key::Up) {
        if (m_itemOn == 0) {
            m_itemOn = menuitems.size() - 1;
        } else {
            m_itemOn--;
        }
        game->startVoidSound(game->m_sfxMenu);
    }
    if (key == Key::Down) {
        if (m_itemOn + 1 >= menuitems.size()) {
            m_itemOn = 0;
        } else {
            m_itemOn++;
        }
        game->startVoidSound(game->m_sfxMenu);
    }
    if (key == Key::Enter && menuitems[m_itemOn].routine) {
        menuitems[m_itemOn].routine(m_menuLayer, m_itemOn);
        game->startVoidSound(game->m_sfxPistol);
        return false;
    }
    return true;
}

constexpr int LOADGRAPHIC_Y = 8;

constexpr int save_page_limit = 17;
const char* saves_pages[] = {
    "Q", "1", "2", "3", "4", "5", "6", "7", "8", "9", "10", "11", "12", "13", "14", "15", "16", NULL};

MainMenu::MainMenu(GUIRenderer* renderer, MenuLayer* menuLayer)
    : Menu(renderer, menuLayer, MenuKind::MainMenu) {
    menuitems = {{1, "M_NGAME", MenuLayer::newGame, 'n', "NEW GAME"},
                 {1, "M_OPTION", nullptr, 'o', "OPTIONS"},
                 {1, "M_LOADG", MenuLayer::loadGame, 'l', "LOAD GAME"},
                 {1, "M_SAVEG", MenuLayer::saveGame, 's', "SAVE GAME"},
                 {1, "M_RDTHIS", nullptr, 'r', "READ THIS"},
                 {1, "M_QUITG", MenuLayer::quitGame, 'q', "QUIT GAME"}};
    x = 97;
    y = 64;

    Game* game = menuLayer->getGame();

    if (!game->isRaven()) {
        if (WadManager::get()->getGameMode() == commercial) {
            y += 8;
            // if (!extended_help_count) {
            menuitems[4] = menuitems[5];
            menuitems.resize(5);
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
        MenuItem item;
        item.status = 1;
        if (!episode.pic_name.empty()) {
            strncpy(item.name, episode.pic_name.c_str(), 8);
        }
        item.alttext = episode.name.c_str();
        item.routine = MenuLayer::selectEpisode;
        item.alphaKey = episode.key;
        menuitems.push_back(item);
    }

    if (!game->isRaven()) {
        if (menuitems.size() <= 4) {
            y = 63;
        } else {
            y = 63 - (menuitems.size() - 4) * (LINEHEIGHT / 2);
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

        MenuItem item;
        if (skill.pic_name) {
            strncpy(item.name, skill.pic_name, 8);
        }
        item.alttext = skill.name;
        item.color = skill.text_color;

        item.routine = MenuLayer::selectSkill;
        item.alphaKey = skill.key;

        if (skill.flags & SI_DEFAULT_SKILL) m_itemOn = i;
        menuitems.push_back(item);
    }

    if (m_itemOn >= menuLayer->getGame()->m_skillInfos.size()) m_itemOn = menuLayer->getGame()->m_skillInfos.size() - 1;
}

void SkillMenu::draw() {
    m_renderer->drawTexture(96, 14, "M_NEWG", 0, false, VPT_STRETCH);
    m_renderer->drawTexture(54, 38, "M_SKILL", 0, false, VPT_STRETCH);
}

static void drawSaveLoadBorder(GUIRenderer* renderer, int x, int y) {
    int i;

    renderer->drawTexture(x - 8, y + 7, "M_LSLEFT", false, CR_DEFAULT, VPT_STRETCH);

    for (i = 0; i < 24; i++) {
        renderer->drawTexture(x, y + 7, "M_LSCNTR", false, CR_DEFAULT, VPT_STRETCH);
        x += 8;
    }

    renderer->drawTexture(x, y + 7, "M_LSRGHT", false, CR_DEFAULT, VPT_STRETCH);
}

static void readSaveStrings(std::array<std::string, load_end>& arr, int page) {
    arr.fill("");
    std::filesystem::path path = utils::getWadDirectory(utils::AppDirectory::Data);

    if (!std::filesystem::exists(path)) {
        std::filesystem::create_directories(path);
    }

    int start = page * (load_end + 1), end = start + (load_end + 1);
    for (auto& file : std::filesystem::directory_iterator(path)) {
        std::string name = file.path().filename().stem().string();
        std::string_view sv = name;
        auto it = sv.find_first_of('_');
        if (it == std::string::npos) continue;
        std::string_view num = sv.substr(0, it);
        sv.remove_prefix(it + 1);
        int index;
        auto res = std::from_chars(num.begin(), num.end(), index);
        if (res.ec != std::errc()) continue;
        if (index < start || index > end) continue;

        int itemIndex = index % (load_end + 1);

        arr[itemIndex] = sv;
    }
}

SaveMenu::SaveMenu(GUIRenderer* renderer, MenuLayer* menuLayer)
    : Menu(renderer, menuLayer, MenuKind::SaveMenu) {
    auto fn = [&](MenuLayer* ml, int c) { onSelect(ml, c); };

    menuitems = {{1, "", fn, '1'},
                 {1, "", fn, '2'},
                 {1, "", fn, '3'},
                 {1, "", fn, '4'},
                 {1, "", fn, '5'},
                 {1, "", fn, '6'},
                 {1, "", fn, '7'}, //jff 3/15/98 extend number of slots
                 {1, "", fn, '8'}};
    x = 80;
    y = 34;

    readSaveStrings(m_saveStrings, 0);
    m_currentPage = 0;
}

bool SaveMenu::keyCallback(Key key, bool down) {
    if (!down) return Menu::keyCallback(key, down);

    if (m_selected == -1) {
        if (m_wantsDelete) {
            if (key == Key::Y) {
                m_menuLayer->getSettingsManager().clearSaveFile(m_itemOn, m_currentPage);
                m_saveStrings[m_itemOn].clear();
                m_wantsDelete = false;
            } else if (key == Key::N) {
                m_wantsDelete = false;
            }
            return false;
        }

        if (key == Key::Delete && !m_saveStrings[m_itemOn].empty()) {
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

            readSaveStrings(m_saveStrings, m_currentPage);
        }
        return Menu::keyCallback(key, down);
    }

    std::string& saveStr = m_saveStrings[m_selected];

    if (key == Key::Enter && !saveStr.empty()) {
        confirm();
        return false;
    } else if (key == Key::Escape) {
        saveStr = m_oldSaveStrings[m_selected];
        m_selected = -1;
        return false;
    } else if (key == Key::Backspace && !saveStr.empty()) {
        saveStr.pop_back();
        return false;
    }

    if (key >= Key::Zero && key <= Key::Z && saveStr.length() <= 23) {
        saveStr += std::tolower((char)key);
    }

    return false;
}

constexpr int VERIFYBOXXORG = 66;
constexpr int VERIFYBOXYORG = 88;

void SaveMenu::draw() {
    int i;
    // current_save_page = current_page;
    // current_save_item = itemOn;

    // if (raven)
    //     return MN_DrawSave();

    //jff 3/15/98 use symbolic load position
    // CPhipps - patch drawing updated
    m_renderer->drawTexture(72, LOADGRAPHIC_Y, "M_SAVEG", false, CR_DEFAULT, VPT_STRETCH);
    for (i = 0; i < load_end; i++) {
        drawSaveLoadBorder(m_renderer, x, y + LINEHEIGHT * i);
        m_menuLayer->writeText(x, y + LINEHEIGHT * i, m_saveStrings[i], m_currentPage == 0 ? CR_DARKEN : CR_DEFAULT);
    }

    m_menuLayer->drawTabs(saves_pages, m_currentPage, 5, 145);

    if (m_selected != -1) {
        i = m_menuLayer->getStringWidth(m_saveStrings[m_selected]);
        m_menuLayer->writeText(x + i, y + LINEHEIGHT * m_selected, "_", CR_DEFAULT);
    }

    if (m_wantsDelete) {
        m_renderer->drawTexture(VERIFYBOXXORG, VERIFYBOXYORG, "M_VBOX", false, CR_DEFAULT, VPT_STRETCH);

        if (m_menuLayer->getSkull()) {
            m_menuLayer->drawString(VERIFYBOXXORG + 8, VERIFYBOXYORG + 8, CR_DEFAULT, "Delete savegame? (Y or N)");
        }
    }
}

void SaveMenu::onSelect(MenuLayer* menuLayer, int choice) {
    m_selected = choice;
    m_oldSaveStrings[choice] = m_saveStrings[choice];
}

void SaveMenu::confirm() {
    m_menuLayer->getSettingsManager().clearSaveFile(m_selected, m_currentPage);
    std::filesystem::path path = utils::getWadDirectory(utils::AppDirectory::Data);
    if (!std::filesystem::exists(path)) {
        std::filesystem::create_directories(path);
    }
    SaveSerializer serializer(m_menuLayer->getGame());
    serializer.serialize(
        m_menuLayer->getSettingsManager().saveFilePath(m_saveStrings[m_selected], m_selected, m_currentPage));
    m_selected = -1;
    m_menuLayer->toggle(false);
}

void SaveMenu::onOpen() {
    readSaveStrings(m_saveStrings, m_currentPage);
}

LoadMenu::LoadMenu(GUIRenderer* renderer, MenuLayer* menuLayer)
    : Menu(renderer, menuLayer, MenuKind::LoadMenu) {
    auto fn = [&](MenuLayer* ml, int c) { onSelect(ml, c); };

    menuitems = {{1, "", fn, '1'},
                 {1, "", fn, '2'},
                 {1, "", fn, '3'},
                 {1, "", fn, '4'},
                 {1, "", fn, '5'},
                 {1, "", fn, '6'},
                 {1, "", fn, '7'}, //jff 3/15/98 extend number of slots
                 {1, "", fn, '8'}};
    x = 80;
    y = 34;

    readSaveStrings(m_saveStrings, 0);
    m_currentPage = 0;
}

void LoadMenu::onSelect(MenuLayer* menuLayer, int choice) {
    if (m_saveStrings[choice].empty()) return;
    SaveDeserializer deserializer(menuLayer->getMapSession(), menuLayer->getGame());
    deserializer.deserialize(
        menuLayer->getSettingsManager().saveFilePath(m_saveStrings[choice], choice, m_currentPage));
    menuLayer->getMapSession().loadedSave();
    menuLayer->toggle(false);
}

bool LoadMenu::keyCallback(Key key, bool down) {
    if (!down) return Menu::keyCallback(key, down);

    if (m_wantsDelete) {
        if (key == Key::Y) {
            m_menuLayer->getSettingsManager().clearSaveFile(m_itemOn, m_currentPage);
            m_saveStrings[m_itemOn].clear();
            m_wantsDelete = false;
        } else if (key == Key::N) {
            m_wantsDelete = false;
        }
        return false;
    }

    if (key == Key::Delete && !m_saveStrings[m_itemOn].empty()) {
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

        readSaveStrings(m_saveStrings, m_currentPage);
    }
    return Menu::keyCallback(key, down);
}

void LoadMenu::draw() {
    m_renderer->drawTexture(72, LOADGRAPHIC_Y, "M_LOADG", false, CR_DEFAULT, VPT_STRETCH);
    for (size_t i = 0; i < load_end; i++) {
        drawSaveLoadBorder(m_renderer, x, y + LINEHEIGHT * i);
        m_menuLayer->writeText(x, y + LINEHEIGHT * i, m_saveStrings[i], CR_DEFAULT);
    }

    m_menuLayer->drawTabs(saves_pages, m_currentPage, 5, 145);

    if (m_wantsDelete) {
        m_renderer->drawTexture(VERIFYBOXXORG, VERIFYBOXYORG, "M_VBOX", false, CR_DEFAULT, VPT_STRETCH);

        if (m_menuLayer->getSkull()) {
            m_menuLayer->drawString(VERIFYBOXXORG + 8, VERIFYBOXYORG + 8, CR_DEFAULT, "Delete savegame? (Y or N)");
        }
    }
}

void LoadMenu::onOpen() {
    readSaveStrings(m_saveStrings, m_currentPage);
}