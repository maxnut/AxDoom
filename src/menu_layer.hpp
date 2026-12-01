#pragma once

#include "menu.hpp"
#include "engine/core/layer.hpp"
#include "gui_renderer.hpp"

namespace doom {
class Game;
}

class GameSession;

class MenuLayer : public Layer {
public:
    MenuLayer(GameSession& gameSession);

    void onInit() override;
    void update(const FrameContext& ctx) override;
    void draw(const FrameContext& ctx) override;

    void toggle(bool state);
    void setCurrentMenu(MenuKind menu);
    void setAndToggleMenu(MenuKind menu, bool state = true) {
        setCurrentMenu(menu);
        toggle(state);
    }
    void drawString(int cx, int cy, std::string_view string);
    void drawStringCentered(int cx, int cy, std::string_view string);
    void writeText(int x, int y, std::string_view string);
    void drawTabs(const char** pages, int page, int m, int y);

    MenuKind getCurrentMenu() const { return m_currentMenu ? m_currentMenu->getKind() : MenuKind::Count; }
    bool getState() const { return m_toggleState; }
    doom::Game* getGame();
    GameSession& getGameSession() { return m_gameSession; }

    void startMessage(const std::string& message, std::function<void(MenuLayer*, int)> routine, bool input);
    void clearSaveFile(int idx, int page);

    short getSkull() const { return m_whichSkull; }

    static void newGame(MenuLayer* menuLayer, int choice);
    static void quitGame(MenuLayer* menuLayer, int choice);
    static void selectSkill(MenuLayer* menuLayer, int choice);
    static void selectEpisode(MenuLayer* menuLayer, int choice);
    static void saveGame(MenuLayer* menuLayer, int choice);
    static void loadGame(MenuLayer* menuLayer, int choice);
    static void readThis(MenuLayer* menuLayer, int choice);

    static void quitResponse(MenuLayer* menuLayer, int choice);

private:
    void responder(Key key);
    void messageResponder(Key key);

    void drawNewItems();
    void drawPanelItems();
    void drawPanelFrame();
    void drawTextShadowed(int x, int y, std::string_view str, std::string_view colorCode);
    void visitorValue(MenuItem* item, int x, int y, int i);
    void drawScrollIndicators();
    void visitor(MenuItem* item, int x, int y, int i);
    void visitor(MenuActionable* item, int x, int y, int i);
    void visitor(MenuTextInput* item, int x, int y, int i);
    void visitor(MenuSlider* item, int x, int y, int i);
    void visitor(MenuKeybind* item, int x, int y, int);
    void visitor(MenuToggle* item, int x, int y, int);
    void visitor(MenuSelection* item, int x, int y, int);

    void drawMenus();

private:
    std::unique_ptr<GUIRenderer> m_guiRenderer = nullptr;
    std::array<std::unique_ptr<Menu>, (size_t)MenuKind::Count> m_menus;
    Menu* m_currentMenu = nullptr;

    short m_whichSkull = 0;
    int m_chosenEpisode = 1;
    float m_skullAnimationCounter = 0;
    bool m_toggleState = false;

    float m_highlightY = 0.f;
    bool m_highlightInit = false;
    float m_animTime = 0.f;
    std::string m_message;
    Menu* m_messageLastMenu = nullptr;
    std::function<void(MenuLayer*, int)> m_messageRoutine;

    GameSession& m_gameSession;
};