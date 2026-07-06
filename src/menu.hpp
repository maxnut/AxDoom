#pragma once

#include "engine/core/input.hpp"
#include <cstdint>
#include <filesystem>
#include <functional>
#include <string>
#include <vector>

class GUIRenderer;
class MenuLayer;

constexpr int SKULLXOFF = -32;
constexpr int LINEHEIGHT = 16;
static const char skullName[2][9] = {"M_SKULL1", "M_SKULL2"};

enum CRangeIdx {
    CR_DEFAULT,
    CR_BRICK,
    CR_TAN,
    CR_GRAY,
    CR_GREEN,
    CR_BROWN,
    CR_GOLD,
    CR_RED,
    CR_BLUE,
    CR_ORANGE,
    CR_YELLOW,
    CR_LIGHTBLUE,
    CR_BLACK,
    CR_PURPLE,
    CR_WHITE,
    CR_HUD_LIMIT,
    CR_DARKEN = CR_HUD_LIMIT,
    CR_DARKEN_BRICK,
    CR_DARKEN_TAN,
    CR_DARKEN_GRAY,
    CR_DARKEN_GREEN,
    CR_DARKEN_BROWN,
    CR_DARKEN_GOLD,
    CR_DARKEN_RED,
    CR_DARKEN_BLUE,
    CR_DARKEN_ORANGE,
    CR_DARKEN_YELLOW,
    CR_DARKEN_LIGHTBLUE,
    CR_DARKEN_BLACK,
    CR_DARKEN_PURPLE,
    CR_DARKEN_WHITE,
    CR_BLOOD,
    CR_BLOOD_GRAY = CR_BLOOD,
    CR_BLOOD_GREEN,
    CR_BLOOD_BLUE,
    CR_BLOOD_YELLOW,
    CR_BLOOD_BLACK,
    CR_BLOOD_PURPLE,
    CR_BLOOD_WHITE,
    CR_BLOOD_ORANGE,
    CR_LIMIT,
};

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

enum class MenuKind { MainMenu, EpisodeMenu, SkillMenu, SaveMenu, LoadMenu, Count };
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
    virtual void draw() = 0;

    MenuKind getKind() const { return m_kind; }
    short getItemOn() const { return m_itemOn; }

public:
    std::vector<MenuItem> menuitems;
    Menu* prevMenu = nullptr; // previous menu
    short x = 0;
    short y = 0; // x,y of menu
    uint8_t flags = 0;

protected:
    short m_itemOn = 0;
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

class SaveMenu : public Menu {
public:
    SaveMenu(GUIRenderer* renderer, MenuLayer* menuLayer);

    void draw() override;
    bool keyCallback(Key key, bool down) override;
    void onOpen() override;

private:
    void onSelect(MenuLayer* menuLayer, int choice);
    void confirm();

private:
    int m_selected = -1;
    int m_currentPage = 0;
    bool m_wantsDelete = false;

    std::array<std::string, load_end> m_saveStrings;
    std::array<std::string, load_end> m_oldSaveStrings;
};

class LoadMenu : public Menu {
public:
    LoadMenu(GUIRenderer* renderer, MenuLayer* menuLayer);

    void draw() override;
    bool keyCallback(Key key, bool down) override;
    void onOpen() override;

private:
    void onSelect(MenuLayer* menuLayer, int choice);

private:
    int m_currentPage = 0;
    bool m_wantsDelete = false;
    std::array<std::string, load_end> m_saveStrings;
};