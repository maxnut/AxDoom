#include "doom_layer.hpp"
#include "doom/angle.hpp"
#include "engine/core/app.hpp"
#include "engine/core/window.hpp"
#include "glm/trigonometric.hpp"
#include "mobj_component.hpp"
#include "select_layer.hpp"
#include "wad/wad.hpp"
#include "engine/world/components/camera_component.hpp"
#include "engine/world/components/mesh_renderer.hpp"

#include <imgui.h>

DoomLayer::DoomLayer(const wad::Map& map) : m_map(map) {}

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

    // for(size_t i = 0; i < m_map.m_sectors.size(); i++) {
    //     m_shapes.push_back(mesher.detectShapesNew(i));
    // }

    std::vector<WallResult> walls = mesher.generateWalls();
    std::vector<GroundResult> ground = mesher.generateGroundNew();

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

    float dt = App::get()->getDeltaTime();
    m_doomAccumulator += dt;

    while(m_doomAccumulator >= DOOM_DT)
    {
        // float forwardInput = input.isKeyHeld(Key::Up) - input.isKeyHeld(Key::Down);
        // float rightInput = input.isKeyHeld(Key::Right) - input.isKeyHeld(Key::Left);
        // bool upInput = input.isKeyPressed(Key::Enter);
        
        // if(forwardInput || rightInput || upInput) {
        //     for(auto& mobj : m_game->m_mobjList) {
        //         mobj->momx = rightInput * doom::MAXMOVE / 3;
        //         mobj->momy = forwardInput * doom::MAXMOVE / 3;
        //         mobj->momz = upInput * doom::MAXMOVE / 3;
        //     }
        // }

        m_game->tick();

        m_doomAccumulator -= DOOM_DT;
    }

    auto& tr = m_camera->getTransform();
    tr.setPosition({m_game->m_viewX.toFloat(), m_game->m_viewZ.toFloat(), m_game->m_viewY.toFloat()});
    tr.setEulerAngles({0, m_game->m_viewAngle.toDegrees(), 0});

    // if(m_canMove) {
    //     auto& tr = m_camera->getTransform();
    //     auto euler = tr.getEulerAngles();
    //     euler += glm::vec3(-input.getMouseDelta().y, input.getMouseDelta().x, 0) * m_cameraSens;
    //     tr.setEulerAngles(euler);

        // float forwardInput = input.isKeyHeld(Key::W) - input.isKeyHeld(Key::S);
        // float rightInput = input.isKeyHeld(Key::D) - input.isKeyHeld(Key::A);

        // glm::vec3 rightMovement = glm::cross(tr.getForwardVector(), tr.getUpVector()) * rightInput;
        // glm::vec3 forwardMovement = tr.getForwardVector() * forwardInput;

        // glm::vec3 totalMovement = rightMovement + forwardMovement;

        // if(glm::length(totalMovement) > 0) {
        //     totalMovement = glm::normalize(totalMovement);
        //     totalMovement *= App::get()->getDeltaTime() * m_cameraSpeed;

        //     tr.setPosition(tr.getPosition() + totalMovement);
        // }
    // }

    if(input.isKeyPressed(Key::Tab)) {
        m_canMove = !m_canMove;

        App::get()->getWindow()->setCursorMode(m_canMove ? CursorMode::Disabled : CursorMode::Visible);
    }

    if(input.isKeyPressed(Key::Escape)) {
        App::get()->setCurrentLayer(std::make_unique<SelectLayer>());
    }

    m_scene.update();

    if(m_resizeRequested) {
        m_camera->getComponent<CameraComponent>()->resize({m_viewportSize.x, m_viewportSize.y});
        m_sceneRenderer.resize({m_viewportSize.x, m_viewportSize.y});
    }
}

void DoomLayer::draw() {
    m_sceneRenderer.draw(&m_scene);
}

void DoomLayer::gui() {
    ImGui::Begin("Performance");
    ImGui::Text("%.3f ms/frame (%.1f FPS)", 1000.0f / ImGui::GetIO().Framerate, ImGui::GetIO().Framerate);
    float ye = m_camera->getTransform().getEulerAngles().y;
    ImGui::Text("ye %.3f %d", ye, m_game->m_viewAngle.m_value);
    ImGui::End();

    if(!m_canMove) {
        ImGui::Begin("Settings");
        ImGui::InputFloat("Camera Speed", &m_cameraSpeed);
        ImGui::InputFloat("Camera Sensitivity", &m_cameraSens);
        auto window = App::get()->getWindow();
        if(ImGui::Button("Toggle Fullscreen")) window->setFullscreen(!window->isFullscreen());
        ImGui::End();
    }

    // m_mapCanvas.draw(m_game.get(), {m_camera->getTransform().getPosition().x, m_camera->getTransform().getPosition().z});

    ImGui::Begin("Viewport");
    ImVec2 viewportSize = ImGui::GetContentRegionAvail();
    ImGui::Image(m_sceneRenderer.getOutput().Get(), viewportSize);
    if((viewportSize.x != m_viewportSize.x || viewportSize.y != m_viewportSize.y) && !ImGui::IsMouseDragging(ImGuiMouseButton_Left) && viewportSize.x > 0 && viewportSize.y > 0) {
        m_viewportSize = {viewportSize.x, viewportSize.y};
        m_resizeRequested = true;
    }
    ImGui::End();

    // ImGui::Begin("Shape Selector");

    // if (ImGui::TreeNode("Shapes")) {

    //     for (size_t i = 0; i < m_shapes.size(); ++i) {
    //         auto& shapes = m_shapes[i];

    //         std::string groupLabel = std::format("Group {} ({} shapes)", i, shapes.size());

    //         bool treeNodeOpen = ImGui::TreeNode(groupLabel.c_str());
    //         if(ImGui::IsItemHovered() && shapes.size() < 100) {
    //             for(auto& shape : shapes) m_mapCanvas.addShapeToDraw(&shape);
    //         }
    //         if(treeNodeOpen) {

    //             ImGuiListClipper clipper;
    //             clipper.Begin(static_cast<int>(shapes.size()));

    //             while (clipper.Step()) {
    //                 for (int j = clipper.DisplayStart; j < clipper.DisplayEnd; ++j) {

    //                     auto* shape = &shapes[j];

    //                     bool selected = (m_selectedShape == shape);

    //                     std::string label =
    //                         "Shape " + std::to_string(j);

    //                     ImGuiTreeNodeFlags flags =
    //                         ImGuiTreeNodeFlags_Leaf |
    //                         ImGuiTreeNodeFlags_NoTreePushOnOpen;

    //                     if (selected) {
    //                         flags |= ImGuiTreeNodeFlags_Selected;
    //                         m_mapCanvas.addShapeToDraw(shape);
    //                     }

    //                     ImGui::TreeNodeEx(label.c_str(), flags);

    //                     if (ImGui::IsItemClicked()) {
    //                         m_selectedShape = shape;
    //                     }
    //                 }
    //             }

    //             ImGui::TreePop();
    //         }
    //     }

    //     ImGui::TreePop();
    // }

    // ImGui::End();
}