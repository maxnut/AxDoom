#include "doom_layer.hpp"
#include "game_session.hpp"

using namespace doom;

void DoomLayer::update(const FrameContext& ctx) {
    m_gameSession.update(ctx);
}

void DoomLayer::draw(const FrameContext& ctx) {
    m_gameSession.draw(ctx);
}