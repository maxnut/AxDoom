#pragma once

#include "doom/game.hpp"
#include "map_canvas.hpp"
#include "mesher.hpp"
#include "engine/core/layer.hpp"
#include "engine/world/scene.hpp"
#include "engine/render/scene_renderer.hpp"

namespace wad { class Map; }

class DoomLayer : public Layer {
public:
	DoomLayer(const wad::Map& map);

	void onInit() override;
	void update() override;
	void draw() override;
	void gui() override;

	std::vector<std::shared_ptr<Mesh>> optimizeMeshes(std::vector<std::shared_ptr<Mesh>> meshes);

private:
	Scene m_scene;
	SceneRenderer m_sceneRenderer{SceneRenderer::Forward};
	MapCanvas m_mapCanvas;
	GameObject* m_camera = nullptr;
	const wad::Map& m_map;
	// const Shape* m_selectedShape = nullptr;
	const ShapeNew* m_selectedShapeNew = nullptr;

	float m_cameraSpeed = 600.f;
	float m_cameraSens = 0.1f;
	bool m_canMove = false;
	glm::vec2 m_viewportSize = {0, 0};
    
	// std::vector<std::vector<Shape>> m_shapes;
	std::vector<std::vector<ShapeNew>> m_shapesNew;
	
	std::unique_ptr<doom::Game> m_game = nullptr;
};