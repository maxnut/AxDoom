#pragma once

#include "imgui.h"
#include "music/music_manager.hpp"
#include "doom_camera.hpp"
#include "doom_scene_renderer.hpp"

#include <filesystem>
#include <memory>

class MapSession {
public:
    MapSession(MusicManager* musicManager, doom::Game* m_game);

    void update(double frac);
    void draw();
    void gui();

    void loadMap(int episode, int map);
    void loadMap(wad::Map* map);
    void reloadMap();
    void loadFromSave(const std::filesystem::path& path);

private:
    void reloadMapInternal();

    void updateWallHeigts();
    void updateSectorData();
    void updateSidedefData();

private:
    wad::Map* m_map = nullptr;
    ImFont* m_bigFont = nullptr;
    MusicManager* m_musicManager = nullptr;
    std::unique_ptr<DoomSceneRenderer> m_sceneRenderer = nullptr;
    doom::Game* m_game = nullptr;
    DoomCamera m_doomCamera;
    Buffer m_sectorBuffer;
    Buffer m_sidedefBuffer;
    std::vector<SectorData> m_sectorData;
    std::vector<SidedefData> m_sidedefData;
    bool m_canMove = true;
    bool m_resizeRequested = false;
    glm::vec2 m_viewportSize = {0, 0};
};