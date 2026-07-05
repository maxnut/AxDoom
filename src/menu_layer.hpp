#pragma once

#include "map_session.hpp"
#include "menu.hpp"
#include "engine/core/layer.hpp"
#include "gui_renderer.hpp"
#include "settings.hpp"
#include <array>
#include <functional>

namespace doom {
class Game;
}

class MenuLayer : public Layer {
public:
    MenuLayer(doom::Game* game, SettingsManager& settingsManager, MapSession& mapSession);

    void onInit() override;
    void update() override;
    void draw() override;

    void toggle(bool state);
    void setCurrentMenu(MenuKind menu);
    void setAndToggleMenu(MenuKind menu, bool state = true) {
        setCurrentMenu(menu);
        toggle(state);
    }

    MenuKind getCurrentMenu() const { return m_currentMenu ? m_currentMenu->getKind() : MenuKind::Count; }
    bool getState() const { return m_toggleState; }
    doom::Game* getGame() { return m_game; }
    SettingsManager& getSettingsManager() { return m_settingsManager; }
    MapSession& getMapSession() { return m_mapSession; }

    void setNewGameCallback(std::function<void(int, int)> callback) { m_newGame = callback; }

    void drawString(int cx, int cy, int color, std::string_view string);
    void drawStringCentered(int cx, int cy, int color, std::string_view string);
    void writeText(int x, int y, std::string_view string, int cm);
    void startMessage(const std::string& message, std::function<void(MenuLayer*, int)> routine, bool input);
    void drawTabs(const char** pages, int page, int m, int y);

    int getPixelWidth(std::string_view string);
    int getStringWidth(std::string_view string);
    int getStringHeight(std::string_view string);
    size_t getItemOn() const { return m_itemOn; }

    short getSkull() const { return m_whichSkull; }

    static void newGame(MenuLayer* menuLayer, int choice);
    static void quitGame(MenuLayer* menuLayer, int choice);
    static void selectSkill(MenuLayer* menuLayer, int choice);
    static void selectEpisode(MenuLayer* menuLayer, int choice);
    static void saveGame(MenuLayer* menuLayer, int choice);
    static void loadGame(MenuLayer* menuLayer, int choice);

    static void quitResponse(MenuLayer* menuLayer, int choice);

private:
    void keyCallback(Key key, bool down);

    void responder(Key key);
    void messageResponder(Key key);

private:
    Font& m_menuFont;
    std::unique_ptr<GUIRenderer> m_guiRenderer = nullptr;
    std::array<std::unique_ptr<Menu>, (size_t)MenuKind::Count> m_menus;
    Menu* m_currentMenu = nullptr;

    size_t m_itemOn = 0;
    short m_whichSkull = 0;
    int m_chosenEpisode = 1;
    float m_skullAnimationCounter = 0;
    bool m_toggleState = false;
    std::string m_message;
    Menu* m_messageLastMenu = nullptr;
    std::function<void(MenuLayer*, int)> m_messageRoutine;
    std::function<void(int, int)> m_newGame;
    std::vector<std::pair<Key, bool>> m_keyboardEvents;

    doom::Game* m_game = nullptr;
    SettingsManager& m_settingsManager;
    MapSession& m_mapSession;
};