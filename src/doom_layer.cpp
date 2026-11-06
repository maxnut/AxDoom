#include "doom_layer.hpp"
#include "app.hpp"
#include "game_session.hpp"

using namespace doom;

void DoomLayer::update(const FrameContext& ctx) {
    if (App::get()->getRenderer()->isWiping()) return;
    m_gameSession.update(ctx);
}

void DoomLayer::draw(const FrameContext& ctx) {
    if (App::get()->getRenderer()->isWiping()) return;
    m_gameSession.draw(ctx);
}