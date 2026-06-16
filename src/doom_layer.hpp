#pragma once

#include "doom/game.hpp"
#include "doom_scene_renderer.hpp"
#include "engine/render/buffer.hpp"
#include "map_canvas.hpp"
#include "mesher.hpp"
#include "engine/core/layer.hpp"
#include "engine/world/scene.hpp"

namespace wad { class Map; }

class DoomLayer : public Layer {
public:
	DoomLayer(const wad::Map& map);

	void onInit() override;
	void update() override;
	void draw() override;
	void gui() override;

	void updateWallHeigts();
	void updateSectorData();
	void updateSidedefData();

public:
	Scene m_scene;
	MapCanvas m_mapCanvas;
	Buffer m_sectorBuffer;
	Buffer m_sidedefBuffer;
	GameObject* m_camera = nullptr;
	GameObject* m_pspriteWp = nullptr, *m_pspriteFl = nullptr;
	const wad::Map& m_map;
	const Shape* m_selectedShape = nullptr;

	double m_doomAccumulator = 0.0f;
	bool m_canMove = false;
	bool m_resizeRequested = false;
	glm::vec2 m_viewportSize = {0, 0};
    
	std::vector<std::vector<Shape>> m_shapes;
    std::vector<SectorData> m_sectorData;
    std::vector<SidedefData> m_sidedefData;
	
	std::unique_ptr<doom::Game> m_game = nullptr;
	std::unique_ptr<DoomSceneRenderer> m_sceneRenderer = nullptr;;

	static constexpr double DOOM_DT = 1.0 / 35.0;
};