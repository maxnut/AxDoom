#include "menu.hpp"
#include "menu_layer.hpp"

using namespace doom;

MainMenu::MainMenu(GUIRenderer* renderer, MenuLayer* menuLayer)
    : Menu(renderer, menuLayer, MenuKind::MainMenu) {
    menuitems = {{1, "M_NGAME", MenuLayer::newGame, 'n', "NEW GAME"},
                 {1, "M_OPTION", nullptr, 'o', "OPTIONS"},
                 {1, "M_LOADG", nullptr, 'l', "LOAD GAME"},
                 {1, "M_SAVEG", nullptr, 's', "SAVE GAME"},
                 {1, "M_RDTHIS", nullptr, 'r', "READ THIS"},
                 {1, "M_QUITG", MenuLayer::quitGame, 'q', "QUIT GAME"}};
    x = 97;
    y = 64;
}

void MainMenu::draw() {
    m_renderer->drawTexture(94, 2, "M_DOOM", 0, false, VPT_STRETCH);
}

EpisodeMenu::EpisodeMenu(GUIRenderer* renderer, MenuLayer* menuLayer)
    : Menu(renderer, menuLayer, MenuKind::MainMenu) {
    x = 48;
    y = 63;
}

void EpisodeMenu::draw() {
    m_renderer->drawTexture(54, y - 25, "M_EPISOD", 0, false, VPT_STRETCH);
}

SkillMenu::SkillMenu(GUIRenderer* renderer, MenuLayer* menuLayer)
    : Menu(renderer, menuLayer, MenuKind::MainMenu) {
    x = 48;
    y = 63;
}

void SkillMenu::draw() {
    m_renderer->drawTexture(96, 14, "M_NEWG", 0, false, VPT_STRETCH);
    m_renderer->drawTexture(54, 38, "M_SKILL", 0, false, VPT_STRETCH);
}
