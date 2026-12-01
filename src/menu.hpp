#pragma once

#include "events.hpp"
#include "menu_item.hpp"
#include "settings.hpp"
#include "engine/core/input.hpp"
#undef LoadMenu

class GUIRenderer;
class MenuLayer;

constexpr int SKULLXOFF = -32;
constexpr int LINEHEIGHT = 16;
static const char skullName[2][9] = {"M_SKULL1", "M_SKULL2"};

enum class MenuKind {
    MainMenu,
    EpisodeMenu,
    SkillMenu,
    SaveMenu,
    LoadMenu,
    OptionsMenu,
    KeybindsMenu,
    KeybindsMovementMenu,
    KeybindsWeaponsMenu,
    KeybindsAutomapMenu,
    KeybindsGameMenu,
    KeybindsCheatsMenu,
    SoundMenu,
    DisplayMenu,
    HudMenu,
    GameplayMenu,
    RewindMenu,
    CameraMenu,
    BehaviorMenu,
    ReadDef1,
    HudExHudMenu,
    HudAutomapMenu,
    Count
};
enum LoadEntries { load1, load2, load3, load4, load5, load6, load7, load_end, load_count };

class Menu {
public:
    Menu(GUIRenderer* renderer, MenuLayer* menuLayer, MenuKind kind)
        : m_renderer(renderer)
        , m_menuLayer(menuLayer)
        , m_kind(kind) {}

    virtual ~Menu() = default;

    virtual void onOpen() {}
    virtual void update() {}
    virtual bool keyCallback(Key key, bool down);
    virtual bool mouseCallback(MouseButton button, bool down);
    virtual void draw() {};

    void ensureVisible();

    MenuKind getKind() const { return m_kind; }
    short getItemOn() const { return m_itemOn; }

protected:
    template <typename T> T* item(size_t i) { return cast<T>(m_menuItems[i].get()); }

public:
    std::vector<std::unique_ptr<MenuItem>> m_menuItems;
    Menu* prevMenu = nullptr; // previous menu
    short x = 0;
    short y = 0; // x,y of menu
    uint8_t flags = 0;

    int m_scrollOffset = 0;
    int m_visibleItems = 0; // 0 = unlimited

    bool m_panelStyle = false;
    std::string m_title;
    std::string m_footer;
    int m_panelX = 0;
    int m_panelY = 0;
    int m_panelWidth = 0;
    int m_rowHeight = LINEHEIGHT;

protected:
    short m_itemOn = 0;
    GUIRenderer* m_renderer = nullptr;
    MenuLayer* m_menuLayer = nullptr;
    MenuKind m_kind = MenuKind::Count;
    std::vector<Subscription> m_subscriptions;
};

class MainMenu : public Menu {
public:
    MainMenu(GUIRenderer* renderer, MenuLayer* menuLayer);

    void draw() override;
};

class EpisodeMenu : public Menu {
public:
    EpisodeMenu(GUIRenderer* renderer, MenuLayer* menuLayer);

    void draw() override;
};

class SkillMenu : public Menu {
public:
    SkillMenu(GUIRenderer* renderer, MenuLayer* menuLayer);

    void draw() override;
};

class SaveMenu : public Menu {
public:
    SaveMenu(GUIRenderer* renderer, MenuLayer* menuLayer);

    void draw() override;
    bool keyCallback(Key key, bool down) override;
    void onOpen() override;

private:
    int m_currentPage = 0;
    bool m_wantsDelete = false;
};

class LoadMenu : public Menu {
public:
    LoadMenu(GUIRenderer* renderer, MenuLayer* menuLayer);

    void draw() override;
    bool keyCallback(Key key, bool down) override;
    void onOpen() override;

private:
    int m_currentPage = 0;
    bool m_wantsDelete = false;
};

class OptionsMenu : public Menu {
public:
    OptionsMenu(GUIRenderer* renderer, MenuLayer* menuLayer);
};

class KeybindsMenu : public Menu {
public:
    KeybindsMenu(GUIRenderer* renderer, MenuLayer* menuLayer);
};

class KeybindCategoryMenu : public Menu {
public:
    KeybindCategoryMenu(GUIRenderer* renderer, MenuLayer* menuLayer, KeybindCategory category);
};

class SoundMenu : public Menu {
public:
    SoundMenu(GUIRenderer* renderer, MenuLayer* menuLayer);
};

class DisplayMenu : public Menu {
public:
    DisplayMenu(GUIRenderer* renderer, MenuLayer* menuLayer);
};

class HudMenu : public Menu {
public:
    HudMenu(GUIRenderer* renderer, MenuLayer* menuLayer);
};

class GameplayMenu : public Menu {
public:
    GameplayMenu(GUIRenderer* renderer, MenuLayer* menuLayer);
};

class RewindMenu : public Menu {
public:
    RewindMenu(GUIRenderer* renderer, MenuLayer* menuLayer);
};

class CameraMenu : public Menu {
public:
    CameraMenu(GUIRenderer* renderer, MenuLayer* menuLayer);
};

class BehaviorMenu : public Menu {
public:
    BehaviorMenu(GUIRenderer* renderer, MenuLayer* menuLayer);
};

void drawReadThis1(GUIRenderer* renderer, MenuLayer* menuLayer);
void drawReadThis2(GUIRenderer* renderer, MenuLayer* menuLayer);

class ReadDef1 : public Menu {
public:
    ReadDef1(GUIRenderer* renderer, MenuLayer* menuLayer);

    void draw() override { m_routine(m_renderer, m_menuLayer); }

public:
    std::function<void(GUIRenderer*, MenuLayer*)> m_routine = nullptr;
};

class HudExHudMenu : public Menu {
public:
    HudExHudMenu(GUIRenderer* renderer, MenuLayer* menuLayer);
};

class HudAutomapMenu : public Menu {
public:
    HudAutomapMenu(GUIRenderer* renderer, MenuLayer* menuLayer);
};