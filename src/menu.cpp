#include "menu.hpp"
#include "app.hpp"
#include "doom/save_deserializer.hpp"
#include "doom/save_serializer.hpp"
#include "engine/core/input.hpp"
#include "menu_item.hpp"
#include "menu_layer.hpp"
#include "game_session.hpp"
#include "settings.hpp"
#include "utils.hpp"
#include "color_range.hpp"
#include "wad_manager.hpp"

#include <cctype>
#include <charconv>
#include <memory>
#include <system_error>

using namespace doom;

bool Menu::keyCallback(Key key, bool down) {
    Game* game = m_menuLayer->getGame();

    if (!m_menuItems[m_itemOn]->keyCallback(key, down, m_itemOn, m_menuLayer)) {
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
    m_menuItems.push_back(std::make_unique<MenuActionable>("M_RDTHIS", "READ THIS", nullptr));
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

        readSaveStrings(m_menuItems, m_currentPage);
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
    // current_save_page = current_page;
    // current_save_item = itemOn;

    // if (raven)
    //     return MN_DrawSave();

    //jff 3/15/98 use symbolic load position
    // CPhipps - patch drawing updated
    m_renderer->drawTexture(72, LOADGRAPHIC_Y, "M_SAVEG", false, CR_DEFAULT, VPT_STRETCH);

    m_menuLayer->drawTabs(saves_pages, m_currentPage, 5, 145);

    if (m_wantsDelete) {
        m_renderer->drawTexture(VERIFYBOXXORG, VERIFYBOXYORG, "M_VBOX", false, CR_DEFAULT, VPT_STRETCH);

        if (m_menuLayer->getSkull()) {
            m_menuLayer->drawString(VERIFYBOXXORG + 8, VERIFYBOXYORG + 8, CR_DEFAULT, "Delete savegame? (Y or N)");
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
        item->m_onSelected = [&](int i, std::string str) {
            if (str.empty()) return;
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

        readSaveStrings(m_menuItems, m_currentPage);
    }
    return Menu::keyCallback(key, down);
}

void LoadMenu::draw() {
    m_renderer->drawTexture(72, LOADGRAPHIC_Y, "M_LOADG", false, CR_DEFAULT, VPT_STRETCH);

    m_menuLayer->drawTabs(saves_pages, m_currentPage, 5, 145);

    if (m_wantsDelete) {
        m_renderer->drawTexture(VERIFYBOXXORG, VERIFYBOXYORG, "M_VBOX", false, CR_DEFAULT, VPT_STRETCH);

        if (m_menuLayer->getSkull()) {
            m_menuLayer->drawString(VERIFYBOXXORG + 8, VERIFYBOXYORG + 8, CR_DEFAULT, "Delete savegame? (Y or N)");
        }
    }
}

void LoadMenu::onOpen() {
    readSaveStrings(m_menuItems, m_currentPage);
}

OptionsMenu::OptionsMenu(GUIRenderer* renderer, MenuLayer* menuLayer)
    : Menu(renderer, menuLayer, MenuKind::MainMenu) {
    m_menuItems.push_back(std::make_unique<MenuActionable>(
        "", "Keybinds", [](MenuLayer* ml, short) { ml->setCurrentMenu(MenuKind::KeybindsMenu); }));
    m_menuItems.push_back(std::make_unique<MenuActionable>(
        "", "Sound", [](MenuLayer* ml, short) { ml->setCurrentMenu(MenuKind::SoundMenu); }));
    m_menuItems.push_back(std::make_unique<MenuActionable>(
        "", "Display", [](MenuLayer* ml, short) { ml->setCurrentMenu(MenuKind::DisplayMenu); }));
    m_menuItems.push_back(std::make_unique<MenuActionable>(
        "", "Hud", [](MenuLayer* ml, short) { ml->setCurrentMenu(MenuKind::HudMenu); }));

    x = 80;
    y = 38;
}

void OptionsMenu::draw() {
    m_renderer->drawTexture(72, LOADGRAPHIC_Y, "M_OPTION", false, CR_DEFAULT, VPT_STRETCH);
}

KeybindsMenu::KeybindsMenu(GUIRenderer* renderer, MenuLayer* menuLayer)
    : Menu(renderer, menuLayer, MenuKind::MainMenu) {
    for (size_t i = 0; i < settings::getKeybinds().size(); i++) {
        auto& binds = settings::getKeybinds()[i];
        auto k = std::make_unique<MenuKeybind>();
        k->m_bindings = binds;
        k->m_prefix = settings::getKeybindName((Keybind)i) + ": ";
        k->m_onChanged = [i](const std::vector<std::variant<Key, MouseButton>>& binds) {
            settings::setKeysFor((Keybind)i, binds);
        };
        m_menuItems.push_back(std::move(k));
    }

    x = 200;
    y = 25;
    m_visibleItems = 10;
}

SoundMenu::SoundMenu(GUIRenderer* renderer, MenuLayer* menuLayer)
    : Menu(renderer, menuLayer, MenuKind::MainMenu) {
    {
        auto s = std::make_unique<MenuSlider>();
        s->m_prefix = "Music Volume: ";
        s->m_value = settings::get<float>("music.volume", 8);
        s->m_onChanged = [](int v) { settings::set("music.volume", (float)v); };
        m_menuItems.push_back(std::move(s));
        settings::addCallback("music.volume",
                              [&]() { item<MenuSlider>(0)->m_value = settings::get<float>("music.volume"); });
    }

    {
        auto s = std::make_unique<MenuSlider>();
        s->m_prefix = "Sound Volume: ";
        s->m_value = settings::get<int>("sfx.volume", 80);
        s->m_max = 127;
        s->m_step = 127 / 10;
        s->m_onChanged = [](int v) { settings::set("sfx.volume", v); };
        settings::addCallback("sfx.volume", [&]() { item<MenuSlider>(1)->m_value = settings::get<int>("sfx.volume"); });
        m_menuItems.push_back(std::move(s));
    }

    {
        auto t = std::make_unique<MenuTextInput>();
        t->m_prefix = "Max Sfx per frame: ";
        t->m_drawBackground = false;
        t->m_inputMode = MenuTextInput::InputMode::Numeric;
        t->m_allowDecimal = false;
        t->m_allowNegative = false;
        t->m_text = std::to_string(settings::get("sfx.max_per_frame", 32));
        t->m_onStopEditing = [](std::optional<std::string> s) {
            if (!s) return;
            uint32_t w;
            auto res = std::from_chars(s->data(), s->data() + s->size(), w);
            if (res.ec != std::errc{}) return;
            settings::set("sfx.max_per_frame", w);
        };
        m_menuItems.push_back(std::move(t));
    }

    {
        auto t = std::make_unique<MenuTextInput>();
        t->m_prefix = "Max Sfx playing:";
        t->m_drawBackground = false;
        t->m_inputMode = MenuTextInput::InputMode::Numeric;
        t->m_allowDecimal = false;
        t->m_allowNegative = false;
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

    settings::addCallback("sfx.max_per_frame", [&]() {
        item<MenuTextInput>(2)->m_text = std::to_string(settings::get("sfx.max_per_frame", 32));
    });

    settings::addCallback("sfx.max_playing", [&]() {
        item<MenuTextInput>(3)->m_text = std::to_string(settings::get("sfx.max_playing", 32));
    });

    x = 160;
    y = 80;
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
        auto t = std::make_unique<MenuToggle>();
        t->m_prefix = "Vsync: ";
        t->m_value = settings::get("display.vsync", true);
        t->m_onChanged = [](bool v) { settings::set("display.vsync", v); };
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
        t->m_prefix = "Resolution width: ";
        t->m_drawBackground = false;
        t->m_inputMode = MenuTextInput::InputMode::Numeric;
        t->m_allowDecimal = false;
        t->m_allowNegative = false;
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
        t->m_drawBackground = false;
        t->m_inputMode = MenuTextInput::InputMode::Numeric;
        t->m_allowDecimal = false;
        t->m_allowNegative = false;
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
        auto t = std::make_unique<MenuTextInput>();
        t->m_prefix = "Max FPS: ";
        t->m_drawBackground = false;
        t->m_inputMode = MenuTextInput::InputMode::Numeric;
        t->m_allowDecimal = false;
        t->m_allowNegative = false;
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

    settings::addCallback("display.fullscreen",
                          [&]() { item<MenuToggle>(0)->m_value = settings::get("display.fullscreen", true); });
    settings::addCallback("display.vsync",
                          [&]() { item<MenuToggle>(1)->m_value = settings::get("display.vsync", true); });
    settings::addCallback("display.auto_resolution", [&]() {
        bool value = settings::get("display.auto_resolution", true);
        item<MenuToggle>(2)->m_value = settings::get("display.auto_resolution", true);
        item<MenuTextInput>(3)->m_interactable = !value;
        item<MenuTextInput>(4)->m_interactable = !value;
    });
    settings::addCallback("display.resolution.width", [&]() {
        item<MenuTextInput>(3)->m_text = std::to_string(settings::get("display.resolution.width", 320));
    });
    settings::addCallback("display.resolution.height", [&]() {
        item<MenuTextInput>(4)->m_text = std::to_string(settings::get("display.resolution.height", 200));
    });
    settings::addCallback("display.fps",
                          [&]() { item<MenuTextInput>(5)->m_text = std::to_string(settings::get("display.fps", 0)); });

    x = 200;
    y = 40;
}

HudMenu::HudMenu(GUIRenderer* renderer, MenuLayer* menuLayer)
    : Menu(renderer, menuLayer, MenuKind::MainMenu) {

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

    settings::addCallback("hud.show_fps",
                          [&]() { item<MenuToggle>(0)->m_value = settings::get("hud.show_fps", false); });
    settings::addCallback("hud.show_timer",
                          [&]() { item<MenuToggle>(1)->m_value = settings::get("hud.show_timer", false); });
    settings::addCallback("hud.show_kills",
                          [&]() { item<MenuToggle>(2)->m_value = settings::get("hud.show_kills", false); });
    settings::addCallback("hud.show_items",
                          [&]() { item<MenuToggle>(3)->m_value = settings::get("hud.show_items", false); });
    settings::addCallback("hud.show_secrets",
                          [&]() { item<MenuToggle>(4)->m_value = settings::get("hud.show_secrets", false); });
    x = 200;
    y = 40;
}