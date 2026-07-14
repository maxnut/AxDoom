#pragma once

#include "engine/core/input.hpp"
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

class GUIRenderer;
class MenuLayer;

constexpr int SKULLXOFF = -32;
constexpr int LINEHEIGHT = 16;
static const char skullName[2][9] = {"M_SKULL1", "M_SKULL2"};

class MenuItem {
public:
    enum Kind { Action, TextInput };

    MenuItem(Kind kind)
        : m_kind(kind) {}

    virtual bool keyCallback(Key key, bool down, short item, MenuLayer* layer) { return false; };

    Kind getKind() const { return m_kind; }

private:
    Kind m_kind;
};

class MenuActionable : public MenuItem {
public:
    MenuActionable()
        : MenuItem(Kind::Action) {}

    MenuActionable(const std::string& picName, const std::string& altText, std::function<void(MenuLayer*, int)> fn)
        : MenuItem(Kind::Action)
        , m_picName(picName)
        , m_altText(altText)
        , m_routine(fn) {}

    bool keyCallback(Key key, bool down, short item, MenuLayer* layer);

    std::string m_picName;
    std::string m_altText;
    std::function<void(MenuLayer*, int)> m_routine = nullptr;
};

class MenuTextInput : public MenuItem {
public:
    MenuTextInput()
        : MenuItem(Kind::TextInput) {}

    MenuTextInput(const std::string& text)
        : MenuItem(Kind::TextInput)
        , m_text(text) {}

    bool keyCallback(Key key, bool down, short item, MenuLayer* layer);

    std::string m_text = "";
    bool m_interactable = true;
    bool m_selected = false;

    std::function<void(int, std::string)> m_onSelected = nullptr;
    std::function<void(std::optional<std::string>)> m_onStopEditing = nullptr;
};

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

protected:
    template <typename T> T* item(size_t i) { return cast<T>(m_menuItems[i].get()); }

public:
    std::vector<std::unique_ptr<MenuItem>> m_menuItems;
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