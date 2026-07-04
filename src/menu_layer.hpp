#pragma once

#include "menu.hpp"
#include "engine/core/layer.hpp"
#include "gui_renderer.hpp"
#include <array>
#include <functional>

namespace doom {
class Game;
}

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

    void setNewGameCallback(std::function<void(int, int)> callback) { m_newGame = callback; }

    static void newGame(MenuLayer* menuLayer, int choice);
    static void selectSkill(MenuLayer* menuLayer, int choice);
    static void selectEpisode(MenuLayer* menuLayer, int choice);

private:
    std::unique_ptr<GUIRenderer> m_guiRenderer = nullptr;
    std::array<std::unique_ptr<Menu>, (size_t)MenuKind::Count> m_menus;
    Menu* m_currentMenu = nullptr;

    size_t m_itemOn = 0;
    short m_whichSkull = 0;
    int m_chosenEpisode = 1;
    float m_skullAnimationCounter = 0;
    bool m_toggleState = false;

    std::function<void(int, int)> m_newGame;

    doom::Game* m_game = nullptr;
};