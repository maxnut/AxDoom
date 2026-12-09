#include "menu.hpp"
#include "doom/defs.hpp"
#include "doom/save_deserializer.hpp"
#include "doom/save_serializer.hpp"
#include "doom/game.hpp"
#include "engine/core/input.hpp"
#include "events.hpp"
#include "menu_item.hpp"
#include "menu_layer.hpp"
#include "settings.hpp"
#include "utils.hpp"
#include "wad_manager.hpp"

#include <charconv>
#include <cmath>
#include <memory>
#include <system_error>

using namespace doom;

bool Menu::keyCallback(Key key, bool down) {
    Game* game = m_menuLayer->getGame();

    if (!m_menuItems.empty() && !m_menuItems[m_itemOn]->keyCallback(key, down, m_itemOn, m_menuLayer)) {
        return false;
    }

    if (down) {
        if (key == Key::Up) {
            if (m_itemOn == 0) {
                m_itemOn = m_menuItems.size() - 1;
            } else {
                m_itemOn--;
            }
            game->startVoidSound(game->m_sfxMenu);
            ensureVisible();
            return true;
        } else if (key == Key::Down) {
            if (m_itemOn + 1 >= m_menuItems.size()) {
                m_itemOn = 0;
            } else {
                m_itemOn++;
            }
            game->startVoidSound(game->m_sfxMenu);
            ensureVisible();
            return true;
        }
    }
    return true;
}

bool Menu::mouseCallback(MouseButton button, bool down) {
    if (!m_menuItems[m_itemOn]->mouseCallback(button, down, m_itemOn, m_menuLayer)) {
        return false;
    }
    return true;
}

void Menu::ensureVisible() {
    if (m_visibleItems <= 0) return;

    int desired = m_itemOn - m_visibleItems / 2;

    desired = std::clamp(desired, 0, std::max(0, (int)m_menuItems.size() - m_visibleItems));

    m_scrollOffset = desired;
}

constexpr int LOADGRAPHIC_Y = 8;

constexpr int save_page_limit = 17;
const char* saves_pages[] = {
    "Q", "1", "2", "3", "4", "5", "6", "7", "8", "9", "10", "11", "12", "13", "14", "15", "16", NULL};

MainMenu::MainMenu(GUIRenderer* renderer, MenuLayer* menuLayer)
    : Menu(renderer, menuLayer, MenuKind::MainMenu) {
    m_menuItems.push_back(std::make_unique<MenuActionable>("M_NGAME", "NEW GAME", MenuLayer::newGame));
    m_menuItems.push_back(std::make_unique<MenuActionable>(
        "M_OPTION", "OPTIONS", [](MenuLayer* ml, int) { ml->setCurrentMenu(MenuKind::OptionsMenu); }));
    m_menuItems.push_back(std::make_unique<MenuActionable>("M_LOADG", "LOAD GAME", MenuLayer::loadGame));
    m_menuItems.push_back(std::make_unique<MenuActionable>("M_SAVEG", "SAVE GAME", MenuLayer::saveGame));
    m_menuItems.push_back(std::make_unique<MenuActionable>("M_RDTHIS", "READ THIS", MenuLayer::readThis));
    m_menuItems.push_back(std::make_unique<MenuActionable>("M_QUITG", "QUIT GAME", MenuLayer::quitGame));

    x = 97;
    y = 64;

    Game* game = menuLayer->getGame();

    if (!game->isRaven()) {
        if (WadManager::get()->getGameMode() == commercial) {
            y += 8;
            // if (!extended_help_count) {
            m_menuItems.erase(m_menuItems.begin() + 4);
            // }
        }
    }
}

void MainMenu::draw() {
    m_renderer->drawTexture(94, 2, "M_DOOM", false, VPT_STRETCH);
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
    m_renderer->drawTexture(54, y - 25, "M_EPISOD", false, VPT_STRETCH);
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
    m_renderer->drawTexture(96, 14, "M_NEWG", false, VPT_STRETCH);
    m_renderer->drawTexture(54, 38, "M_SKILL", false, VPT_STRETCH);
}

static void readSaveStrings(std::vector<std::unique_ptr<MenuItem>>& items, int page) {
    for (auto& item : items) {
        cast<MenuTextInput>(item.get())->m_text.clear();
    }

    std::filesystem::path path = utils::getWadDirectory(utils::AppDirectory::Data);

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
        item->maxLength(23);
        item->m_text = "";
        item->m_onSelected = [&, menuLayer](int i, std::string str) {
            if (!str.empty()) return;
            auto& map = menuLayer->getGame()->m_map;
            std::string mapName;
            menuLayer->getGame()->m_mapInfoManager.mapLumpName(mapName, map.m_episode, map.m_mapNum);
            this->item<MenuTextInput>(i)->m_text = mapName;
        };
        item->m_onStopEditing = [&, i](std::optional<std::string> opt) {
            if (!opt) return;
            m_menuLayer->clearSaveFile(i, m_currentPage);
            std::filesystem::path path = utils::getWadDirectory(utils::AppDirectory::Data);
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

    if (!Menu::keyCallback(key, down)) return false;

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

        readSaveStrings(m_menuItems, m_currentPage);
    }

    if (!m_menuItems[m_itemOn]->keyCallback(key, down, m_itemOn, m_menuLayer)) {
        return false;
    }

    return true;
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
    m_renderer->drawTexture(72, LOADGRAPHIC_Y, "M_SAVEG", false, VPT_STRETCH);

    m_menuLayer->drawTabs(saves_pages, m_currentPage, 5, 145);

    if (m_wantsDelete) {
        m_renderer->drawTexture(VERIFYBOXXORG, VERIFYBOXYORG, "M_VBOX", false, VPT_STRETCH);

        if (m_menuLayer->getSkull()) {
            m_menuLayer->drawString(VERIFYBOXXORG + 8, VERIFYBOXYORG + 8, "Delete savegame? (Y or N)");
        }
    }
}

void SaveMenu::onOpen() {
    readSaveStrings(m_menuItems, m_currentPage);
}

LoadMenu::LoadMenu(GUIRenderer* renderer, MenuLayer* menuLayer)
    : Menu(renderer, menuLayer, MenuKind::LoadMenu) {
    x = 80;
    y = 34;

    m_currentPage = 0;

    for (size_t i = 0; i < load_end; i++) {
        auto item = std::make_unique<MenuTextInput>();
        item->maxLength(23);
        item->m_onSelected = [&, menuLayer](int i, std::string str) {
            if (str.empty()) return;
            events::preLoad.invoke();
            SaveDeserializer deserializer(menuLayer->getGame());
            deserializer.deserialize(utils::saveFilePath(str, i, m_currentPage, load_count));
            events::postLoad.invoke();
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

        readSaveStrings(m_menuItems, m_currentPage);
    }
    return Menu::keyCallback(key, down);
}

void LoadMenu::draw() {
    m_renderer->drawTexture(72, LOADGRAPHIC_Y, "M_LOADG", false, VPT_STRETCH);

    m_menuLayer->drawTabs(saves_pages, m_currentPage, 5, 145);

    if (m_wantsDelete) {
        m_renderer->drawTexture(VERIFYBOXXORG, VERIFYBOXYORG, "M_VBOX", false, VPT_STRETCH);

        if (m_menuLayer->getSkull()) {
            m_menuLayer->drawString(VERIFYBOXXORG + 8, VERIFYBOXYORG + 8, "Delete savegame? (Y or N)");
        }
    }
}

void LoadMenu::onOpen() {
    readSaveStrings(m_menuItems, m_currentPage);
}

OptionsMenu::OptionsMenu(GUIRenderer* renderer, MenuLayer* menuLayer)
    : Menu(renderer, menuLayer, MenuKind::MainMenu) {
    m_menuItems.push_back(std::make_unique<MenuActionable>(
        "", "Gameplay", [](MenuLayer* ml, short) { ml->setCurrentMenu(MenuKind::GameplayMenu); }));
    m_menuItems.push_back(std::make_unique<MenuActionable>(
        "", "Keybinds", [](MenuLayer* ml, short) { ml->setCurrentMenu(MenuKind::KeybindsMenu); }));
    m_menuItems.push_back(std::make_unique<MenuActionable>(
        "", "Sound", [](MenuLayer* ml, short) { ml->setCurrentMenu(MenuKind::SoundMenu); }));
    m_menuItems.push_back(std::make_unique<MenuActionable>(
        "", "Display", [](MenuLayer* ml, short) { ml->setCurrentMenu(MenuKind::DisplayMenu); }));
    m_menuItems.push_back(std::make_unique<MenuActionable>(
        "", "Hud", [](MenuLayer* ml, short) { ml->setCurrentMenu(MenuKind::HudMenu); }));

    m_panelStyle = true;
    m_title = "OPTIONS";
    m_footer = "BKSP BACK    ESC CLOSE";
    m_panelWidth = 180;
    m_panelX = 160 - m_panelWidth / 2;
    m_panelY = 40;
    x = m_panelX + 20;
    y = m_panelY + 26;
}

KeybindsMenu::KeybindsMenu(GUIRenderer* renderer, MenuLayer* menuLayer)
    : Menu(renderer, menuLayer, MenuKind::MainMenu) {
    m_menuItems.push_back(std::make_unique<MenuActionable>(
        "", "Movement", [](MenuLayer* ml, short) { ml->setCurrentMenu(MenuKind::KeybindsMovementMenu); }));
    m_menuItems.push_back(std::make_unique<MenuActionable>(
        "", "Weapons", [](MenuLayer* ml, short) { ml->setCurrentMenu(MenuKind::KeybindsWeaponsMenu); }));
    m_menuItems.push_back(std::make_unique<MenuActionable>(
        "", "Automap", [](MenuLayer* ml, short) { ml->setCurrentMenu(MenuKind::KeybindsAutomapMenu); }));
    m_menuItems.push_back(std::make_unique<MenuActionable>(
        "", "Game", [](MenuLayer* ml, short) { ml->setCurrentMenu(MenuKind::KeybindsGameMenu); }));
    m_menuItems.push_back(std::make_unique<MenuActionable>(
        "", "Cheats", [](MenuLayer* ml, short) { ml->setCurrentMenu(MenuKind::KeybindsCheatsMenu); }));

    m_panelStyle = true;
    m_title = "KEY BINDINGS";
    m_footer = "BKSP BACK    ESC CLOSE";
    m_panelWidth = 200;
    m_panelX = 160 - m_panelWidth / 2;
    m_panelY = 46;
    x = m_panelX + 20;
    y = m_panelY + 26;
}

KeybindCategoryMenu::KeybindCategoryMenu(GUIRenderer* renderer, MenuLayer* menuLayer, KeybindCategory category)
    : Menu(renderer, menuLayer, MenuKind::MainMenu) {
    for (size_t i = 0; i < settings::getKeybinds().size(); i++) {
        if (settings::getKeybindCategory((Keybind)i) != category) continue;

        auto& binds = settings::getKeybinds()[i];
        auto k = std::make_unique<MenuKeybind>();
        k->m_bindings = binds;
        k->m_prefix = settings::getKeybindName((Keybind)i) + ": ";
        k->m_onChanged = [i](const std::vector<std::variant<Key, MouseButton>>& binds) {
            settings::setKeysFor((Keybind)i, binds);
        };
        m_menuItems.push_back(std::move(k));
    }

    m_panelStyle = true;
    m_title = settings::getKeybindCategoryName(category);
    m_footer = "BKSP BACK    ESC CLOSE";
    m_panelWidth = 288;
    m_panelX = 160 - m_panelWidth / 2;
    m_panelY = 28;
    m_visibleItems = 9;
    x = m_panelX + 14;
    y = m_panelY + 26;
}

SoundMenu::SoundMenu(GUIRenderer* renderer, MenuLayer* menuLayer)
    : Menu(renderer, menuLayer, MenuKind::MainMenu) {
    constexpr int volumeSteps = 15;
    constexpr float musicVolumeMax = 10.f;

    {
        auto s = std::make_unique<MenuSlider>();
        s->m_prefix = "Music Volume: ";
        s->m_max = volumeSteps;
        s->m_step = 1;
        s->m_value = (int)std::lround(settings::get<float>("music.volume", 8) * volumeSteps / musicVolumeMax);
        s->m_onChanged = [](float v) { settings::set("music.volume", v * musicVolumeMax / volumeSteps); };
        m_menuItems.push_back(std::move(s));
        m_subscriptions.push_back(settings::addCallback("music.volume", [&]() {
            item<MenuSlider>(0)->m_value =
                (int)std::lround(settings::get<float>("music.volume") * volumeSteps / musicVolumeMax);
        }));
    }

    {
        auto s = std::make_unique<MenuSlider>();
        s->m_prefix = "Sound Volume: ";
        s->m_value = settings::get<int>("sfx.volume", 80);
        s->m_max = 127;
        s->m_step = 127 / volumeSteps;
        s->m_onChanged = [](float v) { settings::set("sfx.volume", (int)std::lround(v)); };
        m_subscriptions.push_back(settings::addCallback(
            "sfx.volume", [&]() { item<MenuSlider>(1)->m_value = settings::get<int>("sfx.volume"); }));
        m_menuItems.push_back(std::move(s));
    }

    {
        auto t = std::make_unique<MenuTextInput>();
        t->numeric(false, 4, 0);
        t->m_prefix = "Max Sfx playing:";
        t->m_drawBackground = false;
        t->m_text = std::to_string(settings::get("sfx.max_playing", 32));
        t->m_onStopEditing = [](std::optional<std::string> s) {
            if (!s) return;
            uint32_t w;
            auto res = std::from_chars(s->data(), s->data() + s->size(), w);
            if (res.ec != std::errc{}) return;
            settings::set("sfx.max_playing", w);
        };
        m_menuItems.push_back(std::move(t));
    }

    m_subscriptions.push_back(settings::addCallback("sfx.max_playing", [&]() {
        item<MenuTextInput>(2)->m_text = std::to_string(settings::get("sfx.max_playing", 32));
    }));

    m_panelStyle = true;
    m_title = "SOUND";
    m_footer = "BKSP BACK    ESC CLOSE";
    m_panelWidth = 248;
    m_panelX = 160 - m_panelWidth / 2;
    m_panelY = 56;
    x = m_panelX + 14;
    y = m_panelY + 26;
}

DisplayMenu::DisplayMenu(GUIRenderer* renderer, MenuLayer* menuLayer)
    : Menu(renderer, menuLayer, MenuKind::MainMenu) {
    {
        auto t = std::make_unique<MenuToggle>();
        t->m_prefix = "Fullscreen: ";
        t->m_value = settings::get("display.fullscreen", false);
        t->m_onChanged = [](bool v) { settings::set("display.fullscreen", v); };
        m_menuItems.push_back(std::move(t));
    }

    {
        std::vector<std::string> options = {"Disabled", "Low Latency", "Enabled"};
        auto t = std::make_unique<MenuSelection>(
            options, settings::get("display.vsyncMode", 2), [](int v, const std::string& label) {
                settings::set("display.vsyncMode", v);
            });
        t->m_prefix = "Vsync: ";
        m_menuItems.push_back(std::move(t));
    }

    bool autoRes = settings::get<bool>("display.auto_resolution", true);

    {
        auto t = std::make_unique<MenuToggle>();
        t->m_prefix = "Auto resolution: ";
        t->m_value = autoRes;
        t->m_onChanged = [](bool v) { settings::set("display.auto_resolution", v); };
        m_menuItems.push_back(std::move(t));
    }

    {
        auto t = std::make_unique<MenuTextInput>();
        t->numeric(false, 6, 0);
        t->m_prefix = "Resolution width: ";
        t->m_drawBackground = false;
        t->m_interactable = !autoRes;
        t->m_text = std::to_string(settings::get("display.resolution.width", 320));
        t->m_onStopEditing = [](std::optional<std::string> s) {
            if (!s) return;
            uint32_t w;
            auto res = std::from_chars(s->data(), s->data() + s->size(), w);
            if (res.ec != std::errc{}) return;
            settings::set("display.resolution.width", w);
        };
        m_menuItems.push_back(std::move(t));
    }

    {
        auto t = std::make_unique<MenuTextInput>();
        t->m_prefix = "Resolution height: ";
        t->numeric(false, 6, 0);
        t->m_drawBackground = false;
        t->m_interactable = !autoRes;
        t->m_text = std::to_string(settings::get("display.resolution.height", 200));
        t->m_onStopEditing = [](std::optional<std::string> s) {
            if (!s) return;
            uint32_t h;
            auto res = std::from_chars(s->data(), s->data() + s->size(), h);
            if (res.ec != std::errc{}) return;
            settings::set("display.resolution.height", h);
        };
        m_menuItems.push_back(std::move(t));
    }

    {
        std::vector<std::string> options = {"Auto", "16:9", "16:10", "4:3", "5:4"};
        auto t = std::make_unique<MenuSelection>(
            options, settings::get("display.aspect", 0), [](int v, const std::string& label) {
                settings::set("display.aspect", v);
            });
        t->m_prefix = "Aspect ratio: ";
        m_menuItems.push_back(std::move(t));
    }

    {
        auto t = std::make_unique<MenuTextInput>();
        t->numeric(false, 5, 0);
        t->m_prefix = "Max FPS: ";
        t->m_drawBackground = false;
        t->m_text = std::to_string(settings::get("display.fps", 0));
        t->m_onStopEditing = [](std::optional<std::string> s) {
            if (!s) return;
            uint32_t f;
            auto res = std::from_chars(s->data(), s->data() + s->size(), f);
            if (res.ec != std::errc{}) return;
            settings::set("display.fps", f);
        };
        m_menuItems.push_back(std::move(t));
    }

    {
        auto t = std::make_unique<MenuToggle>();
        t->m_prefix = "Wipe screen effect: ";
        t->m_value = settings::get("display.wipe_screen", true);
        t->m_onChanged = [](bool v) { settings::set("display.wipe_screen", v); };
        m_menuItems.push_back(std::move(t));
    }

    m_subscriptions.push_back(settings::addCallback(
        "display.fullscreen", [&]() { item<MenuToggle>(0)->m_value = settings::get("display.fullscreen", true); }));
    m_subscriptions.push_back(settings::addCallback("display.vsyncMode", [&]() {
        item<MenuSelection>(1)->m_selectedIndex = settings::get("display.vsyncMode", 2);
    }));
    m_subscriptions.push_back(settings::addCallback("display.auto_resolution", [&]() {
        bool value = settings::get("display.auto_resolution", true);
        item<MenuToggle>(2)->m_value = settings::get("display.auto_resolution", true);
        item<MenuTextInput>(3)->m_interactable = !value;
        item<MenuTextInput>(4)->m_interactable = !value;
    }));
    m_subscriptions.push_back(settings::addCallback("display.resolution.width", [&]() {
        item<MenuTextInput>(3)->m_text = std::to_string(settings::get("display.resolution.width", 320));
    }));
    m_subscriptions.push_back(settings::addCallback("display.resolution.height", [&]() {
        item<MenuTextInput>(4)->m_text = std::to_string(settings::get("display.resolution.height", 200));
    }));
    m_subscriptions.push_back(settings::addCallback(
        "display.aspect", [&]() { item<MenuSelection>(5)->m_selectedIndex = settings::get("display.aspect", 0); }));
    m_subscriptions.push_back(settings::addCallback(
        "display.fps", [&]() { item<MenuTextInput>(6)->m_text = std::to_string(settings::get("display.fps", 0)); }));
    m_subscriptions.push_back(settings::addCallback(
        "display.wipe_screen", [&]() { item<MenuToggle>(7)->m_value = settings::get("display.wipe_screen", true); }));

    m_panelStyle = true;
    m_title = "DISPLAY";
    m_footer = "BKSP BACK    ESC CLOSE";
    m_panelWidth = 260;
    m_panelX = 160 - m_panelWidth / 2;
    m_panelY = 15;
    x = m_panelX + 14;
    y = m_panelY + 26;
}

HudMenu::HudMenu(GUIRenderer* renderer, MenuLayer* menuLayer)
    : Menu(renderer, menuLayer, MenuKind::MainMenu) {
    m_menuItems.push_back(std::make_unique<MenuActionable>(
        "", "Extended Hud", [](MenuLayer* ml, short) { ml->setCurrentMenu(MenuKind::HudExHudMenu); }));

    m_menuItems.push_back(std::make_unique<MenuActionable>(
        "", "Automap", [](MenuLayer* ml, short) { ml->setCurrentMenu(MenuKind::HudAutomapMenu); }));

    {
        auto t = std::make_unique<MenuToggle>();
        t->m_prefix = "Smooth menu cursor: ";
        t->m_value = settings::get("hud.smooth_menu", false);
        t->m_onChanged = [](bool v) { settings::set("hud.smooth_menu", v); };
        m_menuItems.push_back(std::move(t));
    }

    m_subscriptions.push_back(settings::addCallback(
        "hud.smooth_menu", [&]() { item<MenuToggle>(2)->m_value = settings::get("hud.smooth_menu", false); }));

    m_panelStyle = true;
    m_title = "HUD";
    m_footer = "BKSP BACK    ESC CLOSE";
    m_panelWidth = 220;
    m_panelX = 160 - m_panelWidth / 2;
    m_panelY = 50;
    x = m_panelX + 14;
    y = m_panelY + 26;
}

GameplayMenu::GameplayMenu(GUIRenderer* renderer, MenuLayer* menuLayer)
    : Menu(renderer, menuLayer, MenuKind::MainMenu) {
    m_menuItems.push_back(std::make_unique<MenuActionable>(
        "", "Behavior", [](MenuLayer* ml, short) { ml->setCurrentMenu(MenuKind::BehaviorMenu); }));
    m_menuItems.push_back(std::make_unique<MenuActionable>(
        "", "Rewind", [](MenuLayer* ml, short) { ml->setCurrentMenu(MenuKind::RewindMenu); }));
    m_menuItems.push_back(std::make_unique<MenuActionable>(
        "", "Camera", [](MenuLayer* ml, short) { ml->setCurrentMenu(MenuKind::CameraMenu); }));

    m_panelStyle = true;
    m_title = "GAMEPLAY";
    m_footer = "BKSP BACK    ESC CLOSE";
    m_panelWidth = 200;
    m_panelX = 160 - m_panelWidth / 2;
    m_panelY = 52;
    x = m_panelX + 14;
    y = m_panelY + 26;
}

static std::unique_ptr<MenuTextInput>
makeIntInput(const std::string& prefix, const std::string& key, int def, int digits) {
    auto t = std::make_unique<MenuTextInput>();
    t->numeric(false, digits, 0);
    t->m_prefix = prefix;
    t->m_drawBackground = false;
    t->m_text = std::to_string(settings::get(key, def));
    t->m_onStopEditing = [key](std::optional<std::string> s) {
        if (!s) return;
        uint32_t v;
        auto res = std::from_chars(s->data(), s->data() + s->size(), v);
        if (res.ec != std::errc{}) return;
        settings::set(key, v);
    };
    return t;
}

static std::unique_ptr<MenuSlider>
makeFloatSlider(const std::string& prefix, const std::string& key, float def, float min, float max) {
    auto s = std::make_unique<MenuSlider>();
    s->m_prefix = prefix;
    s->m_min = min;
    s->m_max = max;
    s->m_step = 1.f;
    s->m_decimals = 2;
    s->m_value = settings::get(key, def);
    s->m_onChanged = [key](float v) { settings::set(key, v); };
    s->m_style = MenuSlider::Input;
    return s;
}

RewindMenu::RewindMenu(GUIRenderer* renderer, MenuLayer* menuLayer)
    : Menu(renderer, menuLayer, MenuKind::MainMenu) {
    {
        auto t = std::make_unique<MenuToggle>();
        t->m_prefix = "Enabled: ";
        t->m_value = settings::get("rewind.enabled", true);
        t->m_onChanged = [](bool v) { settings::set("rewind.enabled", v); };
        m_menuItems.push_back(std::move(t));
    }
    m_menuItems.push_back(makeIntInput("Snapshots kept: ", "rewind.max_snapshots", 20, 4));
    m_menuItems.push_back(makeIntInput("Tics per snapshot: ", "rewind.tics_per_snapshot", 350, 5));
    m_menuItems.push_back(makeIntInput("Timeout (ms): ", "rewind.timeout", 250, 5));
    m_menuItems.push_back(makeIntInput("Rewind tics: ", "rewind.tics", 35, 4));

    m_subscriptions.push_back(settings::addCallback(
        "rewind.enabled", [&]() { item<MenuToggle>(0)->m_value = settings::get("rewind.enabled", true); }));
    m_subscriptions.push_back(settings::addCallback("rewind.max_snapshots", [&]() {
        item<MenuTextInput>(1)->m_text = std::to_string(settings::get("rewind.max_snapshots", 20));
    }));
    m_subscriptions.push_back(settings::addCallback("rewind.tics_per_snapshot", [&]() {
        item<MenuTextInput>(2)->m_text = std::to_string(settings::get("rewind.tics_per_snapshot", 350));
    }));
    m_subscriptions.push_back(settings::addCallback("rewind.timeout", [&]() {
        item<MenuTextInput>(3)->m_text = std::to_string(settings::get("rewind.timeout", 250));
    }));
    m_subscriptions.push_back(settings::addCallback(
        "rewind.tics", [&]() { item<MenuTextInput>(4)->m_text = std::to_string(settings::get("rewind.tics", 35)); }));

    m_panelStyle = true;
    m_title = "REWIND";
    m_footer = "BKSP BACK    ESC CLOSE";
    m_panelWidth = 260;
    m_panelX = 160 - m_panelWidth / 2;
    m_panelY = 40;
    x = m_panelX + 14;
    y = m_panelY + 26;
}

CameraMenu::CameraMenu(GUIRenderer* renderer, MenuLayer* menuLayer)
    : Menu(renderer, menuLayer, MenuKind::MainMenu) {
    m_menuItems.push_back(makeFloatSlider("Turn sensitivity: ", "camera.sensitivity.horizontal", 20.f, 1.f, 50.f));
    m_menuItems.push_back(makeFloatSlider("Vertical sensitivity: ", "camera.sensitivity.vertical", 5.f, 1.f, 50.f));
    m_menuItems.push_back(makeFloatSlider("Free-aim sensitivity: ", "camera.sensitivity.mouselook", 20.f, 1.f, 50.f));
    m_menuItems.push_back(makeFloatSlider("FOV: ", "camera.fov", 90.f, 60.f, 130.f));

    m_subscriptions.push_back(settings::addCallback("camera.sensitivity.horizontal", [&]() {
        item<MenuSlider>(0)->m_value = settings::get("camera.sensitivity.horizontal", 20.f);
    }));
    m_subscriptions.push_back(settings::addCallback("camera.sensitivity.vertical", [&]() {
        item<MenuSlider>(1)->m_value = settings::get("camera.sensitivity.vertical", 5.f);
    }));
    m_subscriptions.push_back(settings::addCallback("camera.sensitivity.mouselook", [&]() {
        item<MenuSlider>(2)->m_value = settings::get("camera.sensitivity.mouselook", 20.f);
    }));
    m_subscriptions.push_back(settings::addCallback(
        "camera.fov", [&]() { item<MenuSlider>(3)->m_value = settings::get("camera.fov", 90.f); }));

    m_panelStyle = true;
    m_title = "CAMERA";
    m_footer = "BKSP BACK    ESC CLOSE";
    m_panelWidth = 300;
    m_panelX = 160 - m_panelWidth / 2;
    m_panelY = 50;
    x = m_panelX + 14;
    y = m_panelY + 26;
}

BehaviorMenu::BehaviorMenu(GUIRenderer* renderer, MenuLayer* menuLayer)
    : Menu(renderer, menuLayer, MenuKind::MainMenu) {
    {
        auto t = std::make_unique<MenuToggle>();
        t->m_prefix = "Autorun: ";
        t->m_value = settings::get("game.autorun", true);
        t->m_onChanged = [](bool v) { settings::set("game.autorun", v); };
        m_menuItems.push_back(std::move(t));
    }

    {
        auto t = std::make_unique<MenuToggle>();
        t->m_prefix = "Switch weapon on pickup: ";
        t->m_value = settings::get("game.switch_weapon_on_pickup", true);
        t->m_onChanged = [](bool v) { settings::set("game.switch_weapon_on_pickup", v); };
        m_menuItems.push_back(std::move(t));
    }

    {
        auto t = std::make_unique<MenuToggle>();
        t->m_prefix = "Vertical mouse movement: ";
        t->m_value = settings::get("game.vert_mouse_movement", false);
        t->m_onChanged = [](bool v) { settings::set("game.vert_mouse_movement", v); };
        m_menuItems.push_back(std::move(t));
    }

    {
        auto t = std::make_unique<MenuToggle>();
        t->m_prefix = "Freelook: ";
        t->m_value = settings::get("game.freeaim", false);
        t->m_onChanged = [](bool v) { settings::set("game.freeaim", v); };
        m_menuItems.push_back(std::move(t));
    }

    m_menuItems.push_back(makeIntInput("Max tics per frame: ", "game.max_tics", 4, 2));

    m_subscriptions.push_back(settings::addCallback(
        "game.autorun", [&]() { item<MenuToggle>(0)->m_value = settings::get("game.autorun", true); }));
    m_subscriptions.push_back(settings::addCallback("game.switch_weapon_on_pickup", [&]() {
        item<MenuToggle>(1)->m_value = settings::get("game.switch_weapon_on_pickup", true);
    }));
    m_subscriptions.push_back(settings::addCallback("game.vert_mouse_movement", [&]() {
        item<MenuToggle>(2)->m_value = settings::get("game.vert_mouse_movement", false);
    }));
    m_subscriptions.push_back(settings::addCallback(
        "game.freeaim", [&]() { item<MenuToggle>(3)->m_value = settings::get("game.freeaim", false); }));
    m_subscriptions.push_back(settings::addCallback("game.max_tics", [&]() {
        item<MenuTextInput>(4)->m_text = std::to_string(settings::get("game.max_tics", 4));
    }));

    m_panelStyle = true;
    m_title = "BEHAVIOR";
    m_footer = "BKSP BACK    ESC CLOSE";
    m_panelWidth = 260;
    m_panelX = 160 - m_panelWidth / 2;
    m_panelY = 40;
    x = m_panelX + 14;
    y = m_panelY + 26;
}

static void drawCredits(GUIRenderer* renderer, MenuLayer* menuLayer) {
    renderer->clearBorder();
    renderer->drawTexture(0, 0, "CREDIT", false, VPT_STRETCH);
}

static void drawAd(GUIRenderer* renderer, MenuLayer* menuLayer) {
    renderer->clearBorder();
    if (menuLayer->getGame()->m_pwadHelp2Check || WadManager::get()->getGameMode() == doom::shareware)
        renderer->drawTexture(0, 0, "HELP2", false, VPT_STRETCH);
    else
        drawCredits(renderer, menuLayer);
}

static void drawHelp(GUIRenderer* renderer, MenuLayer* menuLayer) {
    const char* helplump = (WadManager::get()->getGameMode() == doom::commercial) ? "HELP" : "HELP1";

    renderer->clearBorder();
    renderer->drawTexture(0, 0, helplump, false, VPT_STRETCH);
}

void drawReadThis1(GUIRenderer* renderer, MenuLayer* menuLayer) {
    if (menuLayer->getGame()->m_pwadHelp2Check || WadManager::get()->getGameMode() == doom::shareware)
        drawAd(renderer, menuLayer);
    else
        drawCredits(renderer, menuLayer);
}

void drawReadThis2(GUIRenderer* renderer, MenuLayer* menuLayer) {
    auto* wm = WadManager::get();

    const char* helplump = (wm->getGameMode() == doom::commercial) ? "HELP" : "HELP1";
    bool pwadmaps = wm->pwadLumpExists("THINGS") || wm->pwadLumpExists("TEXTMAP");

    if (wm->pwadLumpExists(helplump) || !pwadmaps)
        drawHelp(renderer, menuLayer);
    else
        drawCredits(renderer, menuLayer);
}

ReadDef1::ReadDef1(GUIRenderer* renderer, MenuLayer* menuLayer)
    : Menu(renderer, menuLayer, MenuKind::ReadDef1) {
    x = 330;
    y = 175;
    m_routine = drawReadThis1;
}

HudExHudMenu::HudExHudMenu(GUIRenderer* renderer, MenuLayer* menuLayer)
    : Menu(renderer, menuLayer, MenuKind::HudExHudMenu) {
    {
        auto t = std::make_unique<MenuToggle>();
        t->m_prefix = "Show fps: ";
        t->m_value = settings::get("hud.show_fps", false);
        t->m_onChanged = [](bool v) { settings::set("hud.show_fps", v); };
        m_menuItems.push_back(std::move(t));
    }

    {
        auto t = std::make_unique<MenuToggle>();
        t->m_prefix = "Show timer: ";
        t->m_value = settings::get("hud.show_timer", false);
        t->m_onChanged = [](bool v) { settings::set("hud.show_timer", v); };
        m_menuItems.push_back(std::move(t));
    }

    {
        auto t = std::make_unique<MenuToggle>();
        t->m_prefix = "Show kills: ";
        t->m_value = settings::get("hud.show_kills", false);
        t->m_onChanged = [](bool v) { settings::set("hud.show_kills", v); };
        m_menuItems.push_back(std::move(t));
    }

    {
        auto t = std::make_unique<MenuToggle>();
        t->m_prefix = "Show items: ";
        t->m_value = settings::get("hud.show_items", false);
        t->m_onChanged = [](bool v) { settings::set("hud.show_items", v); };
        m_menuItems.push_back(std::move(t));
    }

    {
        auto t = std::make_unique<MenuToggle>();
        t->m_prefix = "Show secrets: ";
        t->m_value = settings::get("hud.show_secrets", false);
        t->m_onChanged = [](bool v) { settings::set("hud.show_secrets", v); };
        m_menuItems.push_back(std::move(t));
    }

    m_subscriptions.push_back(settings::addCallback(
        "hud.show_fps", [&]() { item<MenuToggle>(0)->m_value = settings::get("hud.show_fps", false); }));
    m_subscriptions.push_back(settings::addCallback(
        "hud.show_timer", [&]() { item<MenuToggle>(1)->m_value = settings::get("hud.show_timer", false); }));
    m_subscriptions.push_back(settings::addCallback(
        "hud.show_kills", [&]() { item<MenuToggle>(2)->m_value = settings::get("hud.show_kills", false); }));
    m_subscriptions.push_back(settings::addCallback(
        "hud.show_items", [&]() { item<MenuToggle>(3)->m_value = settings::get("hud.show_items", false); }));
    m_subscriptions.push_back(settings::addCallback(
        "hud.show_secrets", [&]() { item<MenuToggle>(4)->m_value = settings::get("hud.show_secrets", false); }));

    m_panelStyle = true;
    m_title = "EXTENDED HUD";
    m_footer = "BKSP BACK    ESC CLOSE";
    m_panelWidth = 260;
    m_panelX = 160 - m_panelWidth / 2;
    m_panelY = 40;
    x = m_panelX + 14;
    y = m_panelY + 26;
}

HudAutomapMenu::HudAutomapMenu(GUIRenderer* renderer, MenuLayer* menuLayer)
    : Menu(renderer, menuLayer, MenuKind::HudAutomapMenu) {
    {
        auto t = std::make_unique<MenuToggle>();
        t->m_prefix = "Show coordinates: ";
        t->m_value = settings::get("hud.automap.show_coordinates", false);
        t->m_onChanged = [](bool v) { settings::set("hud.automap.show_coordinates", v); };
        m_menuItems.push_back(std::move(t));
    }

    {
        auto t = std::make_unique<MenuToggle>();
        t->m_prefix = "Show map name: ";
        t->m_value = settings::get("hud.automap.show_name", true);
        t->m_onChanged = [](bool v) { settings::set("hud.automap.show_name", v); };
        m_menuItems.push_back(std::move(t));
    }

    m_subscriptions.push_back(settings::addCallback("hud.automap.show_coordinates", [&]() {
        item<MenuToggle>(0)->m_value = settings::get("hud.automap.show_coordinates", false);
    }));
    m_subscriptions.push_back(settings::addCallback("hud.automap.show_name", [&]() {
        item<MenuToggle>(1)->m_value = settings::get("hud.automap.show_name", true);
    }));

    m_panelStyle = true;
    m_title = "AUTOMAP";
    m_footer = "BKSP BACK    ESC CLOSE";
    m_panelWidth = 260;
    m_panelX = 160 - m_panelWidth / 2;
    m_panelY = 60;
    x = m_panelX + 14;
    y = m_panelY + 26;
}