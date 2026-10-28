#pragma once

#include "engine/core/layer.hpp"

class GameSession;

class DoomLayer : public Layer {
public:
    DoomLayer(GameSession& gameSession) : m_gameSession(gameSession) {}

    void update(const FrameContext& ctx) override;
    void draw(const FrameContext& ctx) override;

public:
    GameSession& m_gameSession;
};