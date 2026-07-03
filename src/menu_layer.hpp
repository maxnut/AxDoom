#pragma once

#include "engine/core/layer.hpp"
#include "gui_renderer.hpp"
#include <array>
#include <functional>

namespace doom {
class Game;
}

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

enum class MenuKind { MainMenu, SkillMenu, Count };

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

class SkillMenu : public Menu {
public:
    SkillMenu(GUIRenderer* renderer, MenuLayer* menuLayer);

    void draw() override;
};

class MenuLayer : public Layer {
public:
    MenuLayer(doom::Game* game);

    void onInit() override;
    void update() override;
    void draw() override;

    void toggle(bool state) { m_toggleState = state; }
    void setCurrentMenu(MenuKind menu);
    void setAndToggleMenu(MenuKind menu, bool state = true) {
        setCurrentMenu(menu);
        toggle(state);
    }

    MenuKind getCurrentMenu() const { return m_currentMenu ? m_currentMenu->getKind() : MenuKind::Count; }
    bool getState() const { return m_toggleState; }
    doom::Game* getGame() { return m_game; }

    void setNewGameCallback(std::function<void(int)> callback) { m_newGame = callback; }

    static void newGame(MenuLayer* menuLayer, int choice);
    static void selectSkill(MenuLayer* menuLayer, int choice);

private:
    std::unique_ptr<GUIRenderer> m_guiRenderer = nullptr;
    std::array<std::unique_ptr<Menu>, (size_t)MenuKind::Count> m_menus;
    Menu* m_currentMenu = nullptr;

    size_t m_itemOn = 0;
    short m_whichSkull = 0;
    float m_skullAnimationCounter = 0;
    bool m_toggleState = false;

    std::function<void(int)> m_newGame;

    doom::Game* m_game = nullptr;
};