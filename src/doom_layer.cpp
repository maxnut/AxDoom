#include "doom_layer.hpp"
#include "game_session.hpp"

using namespace doom;

void DoomLayer::update() {
    m_gameSession.update();
}

void DoomLayer::draw() {
    m_gameSession.draw();
}

void DoomLayer::gui() {}