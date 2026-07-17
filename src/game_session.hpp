#pragma once

#include "args.hpp"
#include "music/music_manager.hpp"
#include "doom_camera.hpp"
#include "doom_scene_renderer.hpp"
#include "status_bar.hpp"

#include <filesystem>
#include <memory>

enum class PauseReason {
    Menu = 1<<0,
    ImGuiSettings = 1<<1
};

class GameSession {
public:
    GameSession(const Args& args);

    void update();
    void draw();

    void loadMap(int episode, int map, bool newGame);
    void loadMap(wad::Map* map, bool newGame);
    void reloadMap();
    void loadFromSave(const std::filesystem::path& path);

    void pause(PauseReason reason) { m_pauseReasons |= (uint8_t)reason; }
    void unpause(PauseReason reason) { m_pauseReasons &= ~(uint8_t)reason; }

    doom::Game* getGame() { return m_game.get(); }
    MusicManager& getMusicManager() { return m_musicManager.value(); }

private:
    void reloadMapInternal();
    void handleArgs(const Args& args);
    void setupCheatOverrides();

    void updateWallHeigts();
    void updateSectorData();
    void updateSidedefData();

private:
    wad::Map* m_map = nullptr;
    std::unique_ptr<DoomSceneRenderer> m_sceneRenderer = nullptr;
    std::unique_ptr<doom::Game> m_game = nullptr;
    std::optional<MusicManager> m_musicManager = std::nullopt;
    std::optional<StatusBar> m_statusBar = std::nullopt;
    GUIRenderer m_guiRenderer;
    DoomCamera m_doomCamera;
    Buffer m_sectorBuffer;
    Buffer m_sidedefBuffer;
    std::vector<SectorData> m_sectorData;
    std::vector<SidedefData> m_sidedefData;
    bool m_canMove = true;
    bool m_resizeRequested = false;
    glm::vec2 m_viewportSize = {0, 0};
    double m_doomAccumulator = 0.0f;
    uint8_t m_pauseReasons = 0;
    LumpTexture m_bgTexture;
};