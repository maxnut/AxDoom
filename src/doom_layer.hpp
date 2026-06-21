#pragma once

#include "args.hpp"
#include "doom/game.hpp"
#include "doom/music/music_manager.hpp"
#include "doom_camera.hpp"
#include "doom_scene_renderer.hpp"
#include "engine/render/buffer.hpp"
#include "map_canvas.hpp"
#include "mesher.hpp"
#include "engine/core/layer.hpp"

namespace wad {
class Map;
}

class DoomLayer : public Layer {
public:
    DoomLayer(Args args) : m_args(args) {}

    void onInit() override;
    void update() override;
    void draw() override;
    void gui() override;

private:
    void updateWallHeigts();
    void updateSectorData();
    void updateSidedefData();
    void loadMap(int episode, int map);
    void loadMap(wad::Map& map);
    void startMusic(doom::MusicEnum music);
	doom::MusicEnum mapMusic(int episode, int map);

public:
    MapCanvas m_mapCanvas;
    Buffer m_sectorBuffer;
    Buffer m_sidedefBuffer;
    DoomCamera m_doomCamera;
    wad::Map* m_map = nullptr;
    const Shape* m_selectedShape = nullptr;

    double m_doomAccumulator = 0.0f;
    bool m_canMove = true;
    bool m_resizeRequested = false;
    glm::vec2 m_viewportSize = {0, 0};

    std::vector<std::vector<Shape>> m_shapes;
    std::vector<SectorData> m_sectorData;
    std::vector<SidedefData> m_sidedefData;

    std::unique_ptr<doom::Game> m_game = nullptr;
    std::unique_ptr<DoomSceneRenderer> m_sceneRenderer = nullptr;
    std::unique_ptr<doom::MusicManager> m_musicManager = nullptr;

	int m_guiEpisode = 1, m_guiMap = 1, m_guiVsync = 3, m_guiFPSLimit = 0;
	int m_prevEpisode = -1, m_prevMap = -1;

    Args m_args;

    static constexpr double DOOM_DT = 1.0 / 35.0;
};