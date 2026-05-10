#include "doom_layer.hpp"
#include "engine/core/app.hpp"
#include "engine/core/window.hpp"
#include "mobj_component.hpp"
#include "select_layer.hpp"
#include "wad/wad.hpp"
#include "engine/world/components/camera_component.hpp"
#include "engine/world/components/mesh_renderer.hpp"

#include <imgui.h>

DoomLayer::DoomLayer(const wad::Map& map) : m_map(map) {
}

void DoomLayer::onInit() {
    m_game = std::make_unique<doom::DoomGame>();
    m_game->loadMap(m_map);
    auto deviceManager = App::get()->getDeviceManager();

    m_camera = m_scene.addGameObject();
    auto cameraComponent = m_camera->addComponent<CameraComponent>();
    cameraComponent->resize(App::get()->getWindow()->getResolution());

    for(auto& mobj : m_game->m_mobjList) {
        GameObject* obj = m_scene.addGameObject();
        obj->addComponent<MeshRenderer>();
        auto comp = obj->addComponent<MobjComponent>();
        comp->setMobj(mobj);
        comp->setCamera(m_camera);
    }

    Mesher mesher(m_map);

    for(size_t i = 0; i < m_map.m_sectors.size(); i++) {
        m_shapes.push_back(mesher.detectShapes(i));
    }
    
    std::vector<WallResult> walls = mesher.generateWalls();
    std::vector<GroundResult> ground = mesher.generateGround();

    for(const auto& meshRes : ground) {
        auto staticMesh = m_scene.addGameObject();
        auto meshRenderer = staticMesh->addComponent<MeshRenderer>();
        meshRenderer->setMesh(meshRes.m_mesh);
        meshRenderer->setMaterial(meshRes.m_material);
    }

    for(const auto& meshRes : walls) {
        auto staticMesh = m_scene.addGameObject();
        auto meshRenderer = staticMesh->addComponent<MeshRenderer>();
        meshRenderer->setMesh(meshRes.m_mesh);
        meshRenderer->setMaterial(meshRes.m_material);
    }
}

void DoomLayer::update() {
    auto& input = App::get()->getInput();

    {
        float forwardInput = input.isKeyHeld(Key::Up) - input.isKeyHeld(Key::Down);
        float rightInput = input.isKeyHeld(Key::Right) - input.isKeyHeld(Key::Left);
        bool upInput = input.isKeyPressed(Key::Enter);
        
        if(forwardInput || rightInput || upInput) {
            for(auto& mobj : m_game->m_mobjList) {
                mobj->momx = rightInput * doom::MAXMOVE / 3;
                mobj->momy = forwardInput * doom::MAXMOVE / 3;
                mobj->momz = upInput * doom::MAXMOVE / 3;
            }
        }
    }

    m_game->m_playManager.tick();

    if(m_canMove) {
        auto& tr = m_camera->getTransform();
        auto euler = tr.getEulerAngles();
        euler += glm::vec3(-input.getMouseDelta().y, input.getMouseDelta().x, 0) * m_cameraSens;
        tr.setEulerAngles(euler);

        float forwardInput = input.isKeyHeld(Key::W) - input.isKeyHeld(Key::S);
        float rightInput = input.isKeyHeld(Key::D) - input.isKeyHeld(Key::A);

        glm::vec3 rightMovement = glm::cross(tr.getForwardVector(), tr.getUpVector()) * rightInput;
        glm::vec3 forwardMovement = tr.getForwardVector() * forwardInput;

        glm::vec3 totalMovement = rightMovement + forwardMovement;

        if(glm::length(totalMovement) > 0) {
            totalMovement = glm::normalize(totalMovement);
            totalMovement *= App::get()->getDeltaTime() * m_cameraSpeed;

            tr.setPosition(tr.getPosition() + totalMovement);
        }
    }

    if(input.isKeyPressed(Key::Tab)) {
        m_canMove = !m_canMove;

        App::get()->getWindow()->setCursorMode(m_canMove ? CursorMode::Disabled : CursorMode::Visible);
    }

    if(input.isKeyPressed(Key::Escape)) {
        App::get()->setCurrentLayer(std::make_unique<SelectLayer>());
    }

    m_scene.update();
}

void DoomLayer::draw() {
    m_sceneRenderer.draw(&m_scene);
}

void canvas(const Shape& shape, const wad::Map* map) {
    ImGui::Begin("Line Canvas");

    // Settings
    ImVec2 canvas_size = ImGui::GetContentRegionAvail();
    ImVec2 canvas_pos = ImGui::GetCursorScreenPos();
    ImVec2 canvas_end = {canvas_pos.x + canvas_size.x, canvas_pos.y + canvas_size.y};
    ImDrawList* draw_list = ImGui::GetWindowDrawList();
    draw_list->AddRectFilled(canvas_pos, canvas_end, IM_COL32(50, 50, 50, 255)); // Background
    draw_list->AddRect(canvas_pos, canvas_end, IM_COL32(255, 255, 255, 255));   // Border

    // Pan and Zoom (static vars to persist)
    static ImVec2 offset = ImVec2(0, 0);
    static float zoom = 100.0f;

    // Handle interaction
    ImGui::InvisibleButton("canvas", canvas_size, ImGuiButtonFlags_MouseButtonRight | ImGuiButtonFlags_MouseButtonLeft);
    bool is_hovered = ImGui::IsItemHovered();
    bool is_active = ImGui::IsItemActive();

    if (is_active && ImGui::IsMouseDragging(ImGuiMouseButton_Left)) {
        offset.x += ImGui::GetIO().MouseDelta.x;
        offset.y += ImGui::GetIO().MouseDelta.y;
    }

    // Zoom with scroll
    if (is_hovered) {
        float scroll = ImGui::GetIO().MouseWheel;
        if (scroll != 0.0f) {
            zoom *= (scroll > 0) ? 1.1f : 0.9f;
            if (zoom < 10.0f) zoom = 10.0f;
        }
    }

    glm::vec2 aabbMin = {std::numeric_limits<float>::max(), std::numeric_limits<float>::max()};
    glm::vec2 aabbMax = {-std::numeric_limits<float>::max(), -std::numeric_limits<float>::max()};

    for(const wad::Linedef& linedef : shape.m_linedefs) {
        const wad::Vertex& start = map->m_vertices[linedef.m_startVertex];
        const wad::Vertex& end = map->m_vertices[linedef.m_endVertex];

        aabbMin.x = glm::min(aabbMin.x, (float)glm::min(start.m_xPosition, end.m_xPosition));
        aabbMin.y = glm::min(aabbMin.y, (float)glm::min(start.m_yPosition, end.m_yPosition));

        aabbMax.x = glm::max(aabbMax.x, (float)glm::max(start.m_xPosition, end.m_xPosition));
        aabbMax.y = glm::max(aabbMax.y, (float)glm::max(start.m_yPosition, end.m_yPosition));
    }
    glm::vec2 aabbSize = aabbMax - aabbMin;
    for (const auto& line : shape.m_linedefs) {
        wad::Vertex start = map->m_vertices[line.m_startVertex];
        wad::Vertex end = map->m_vertices[line.m_endVertex];

        // Normalize to [0,1]
        glm::vec2 normStart = (glm::vec2(start.m_xPosition, start.m_yPosition) - aabbMin) / aabbSize;
        glm::vec2 normEnd = (glm::vec2(end.m_xPosition, end.m_yPosition) - aabbMin) / aabbSize;

        // Convert to screen coordinates
        ImVec2 p1 = {canvas_pos.x + offset.x + normStart.x * zoom, canvas_pos.y + offset.y + normStart.y * zoom};
        ImVec2 p2 = {canvas_pos.x + offset.x + normEnd.x * zoom, canvas_pos.y + offset.y + normEnd.y * zoom};
        
        draw_list->AddLine(p1, p2, IM_COL32(200, 200, 200, 255), 2.0f);
    }

    ImGui::End();
}

void DoomLayer::gui() {
    ImGui::Begin("Performance");
    ImGui::Text("%.3f ms/frame (%.1f FPS)", 1000.0f / ImGui::GetIO().Framerate, ImGui::GetIO().Framerate);
    ImGui::End();

    if(!m_canMove) {
        ImGui::Begin("Settings");
        ImGui::InputFloat("Camera Speed", &m_cameraSpeed);
        ImGui::InputFloat("Camera Sensitivity", &m_cameraSens);
        auto window = App::get()->getWindow();
        if(ImGui::Button("Toggle Fullscreen")) window->setFullscreen(!window->isFullscreen());
        ImGui::End();

        m_mapCanvas.draw(m_game.get(), {m_camera->getTransform().getPosition().x, m_camera->getTransform().getPosition().z});
    }

    ImGui::Begin("Viewport");
    ImVec2 viewportSize = ImGui::GetContentRegionAvail();
    if((viewportSize.x != m_viewportSize.x || viewportSize.y != m_viewportSize.y) && !ImGui::IsMouseDragging(ImGuiMouseButton_Left) && viewportSize.x > 0 && viewportSize.y > 0) {
        m_viewportSize = {viewportSize.x, viewportSize.y};
        m_camera->getComponent<CameraComponent>()->resize({viewportSize.x, viewportSize.y});
        m_sceneRenderer.resize({viewportSize.x, viewportSize.y});
    }
    ImGui::Image(m_sceneRenderer.getOutput().Get(), viewportSize);
    ImGui::End();

    // ImGui::Begin("Shape Selector");

    // if(ImGui::TreeNode("Shapes")) {
    //     for(size_t i = 0; i < m_shapes.size(); i++) {
    //         const auto& shapes = m_shapes[i];
    //         if(ImGui::TreeNode(std::to_string(i).c_str())) {
    //             for(size_t j = 0; j < shapes.size(); j++) {
    //                 if(ImGui::TreeNode((std::to_string(j) + " " + std::to_string(i)).c_str())) {
    //                     if(ImGui::IsItemClicked()) {
    //                         m_selectedShape = &m_shapes[i][j];
    //                     }
    //                     ImGui::TreePop();
    //                 }
    //             }
    //             ImGui::TreePop();
    //         }
    //     }
    //     ImGui::TreePop();
    // }

    // if(m_selectedShape)
    //     canvas(*m_selectedShape, m_map);

    // ImGui::End();
}