#pragma once

#include <cstdint>
#include <functional>

class GUIRenderer;
class MenuLayer;

struct MenuItem {
    short status = 0; // 0 = no cursor here, 1 = ok, 2 = arrows ok
    char name[10];

    // choice = menu item #.
    // if status = 2,
    //   choice=0:leftarrow,1:rightarrow
    std::function<void(MenuLayer*, int)> routine = nullptr;
    char alphaKey = 0; // hotkey in menu
    const char* alttext = nullptr;
    int color = 0;
};

constexpr int MENUF_TEXTINPUT = 0x01;

enum class MenuKind { MainMenu, EpisodeMenu, SkillMenu, Count };

class Menu {
public:
    Menu(GUIRenderer* renderer, MenuLayer* menuLayer, MenuKind kind)
        : m_renderer(renderer)
        , m_menuLayer(menuLayer)
        , m_kind(kind) {}

    virtual ~Menu() = default;

    virtual void update() {}
    virtual void draw() = 0;

    MenuKind getKind() const { return m_kind; }

public:
    std::vector<MenuItem> menuitems;
    Menu* prevMenu = nullptr; // previous menu
    short x = 0;
    short y = 0; // x,y of menu
    short lastOn = 0; // last item user was on in menu
    uint8_t flags = 0;

protected:
    GUIRenderer* m_renderer = nullptr;
    MenuLayer* m_menuLayer = nullptr;
    MenuKind m_kind = MenuKind::Count;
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