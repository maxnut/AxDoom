#pragma once

#include "engine/core/frame_context.hpp"
#include "args.hpp"
#include "automap.hpp"
#include "doom_camera.hpp"
#include "doom_scene_renderer.hpp"
#include "engine/core/window.hpp"
#include "events.hpp"
#include "extended_hud.hpp"
#include "status_bar.hpp"
#include "doom/game.hpp"

enum class PauseReason : uint8_t { Menu = 1 << 0, Pause = 1 << 1, ImGui = 1 << 2 };

class GameSession {
public:
    GameSession(const Args& args);

    void update(const FrameContext& ctx);
    void draw(const FrameContext& ctx);

    void pause(PauseReason reason) { m_pauseReasons |= (uint8_t)reason; }
    void unpause(PauseReason reason) { m_pauseReasons &= ~(uint8_t)reason; }

    doom::Game* getGame() { return m_game.get(); }

private:
    void reloadMapInternal();
    void handleArgs(const Args& args);

    void updateWallHeigts();
    void updateSectorData();
    void updateAnimations();

    void drawMessage();
    void drawPause();

    double speedForLevel(int level) const { return std::pow(2.0, level / 2.0); }
    double getDoomDT() const { return doom::DOOM_DT / speedForLevel(m_speedLevel); }

private:
    std::unique_ptr<DoomSceneRenderer> m_sceneRenderer = nullptr;
    std::unique_ptr<doom::Game> m_game = nullptr;
    std::optional<StatusBar> m_statusBar = std::nullopt;
    std::optional<Automap> m_automap = std::nullopt;
    std::optional<ExtendedHud> m_extendedHud = std::nullopt;
    GUIRenderer m_guiRenderer;
    DoomCamera m_doomCamera;
    Buffer m_sectorBuffer;
    Buffer m_sidedefBuffer;
    std::vector<SectorData> m_sectorData;
    std::vector<SidedefData> m_sidedefData;
    bool m_canMove = true;
    bool m_resizeRequested = false;
    bool m_wipeRequested = false;
    bool m_skipNextFrameAccum = false;
    glm::vec2 m_viewportSize = {0, 0};
    double m_doomAccumulator = 0.0;
    int m_speedLevel = 0;
    uint8_t m_pauseReasons = 0;
    LumpTexture m_bgTexture;
    doom::GameState m_gameStateLate{};
    uint32_t m_startEpisode = 0, m_startMap = 0;
    Input m_input;
    InputHandle m_inputHandle;
    Subscription m_loadMapSubscription;
    std::vector<Subscription> m_subscriptions;
};