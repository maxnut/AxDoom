#include "doom_layer.hpp"
#include "doom/angle.hpp"
#include "doom/player.hpp"
#include "engine/core/app.hpp"
#include "engine/core/window.hpp"
#include "mesher.hpp"
#include "plane_component.hpp"
#include "psprite_component.hpp"
#include "select_layer.hpp"
#include "wad/wad.hpp"
#include "engine/world/components/camera_component.hpp"
#include "engine/world/components/mesh_renderer.hpp"
#include "wad_manager.hpp"

#include <algorithm>
#include <imgui.h>
#include <ankerl/unordered_dense.h>
#include <iterator>

DoomLayer::DoomLayer(const wad::Map& map)
    : m_map(map) {}

void DoomLayer::onInit() {
    WadManager::get()->getPalettesTexture();
    WadManager::get()->getColormapTexture();

    m_game = std::make_unique<doom::DoomGame>();
    m_game->loadMap(m_map);

    auto deviceManager = App::get()->getDeviceManager();

    m_sectorData.reserve(m_game->m_map.m_sectors.size());
    for(auto& sector : m_game->m_map.m_sectors) {
        m_sectorData.emplace_back(sector.lightlevel, sector.floorheight.toFloat(), sector.ceilingheight.toFloat(), sector.floorheight.toFloat(), sector.ceilingheight.toFloat());
    }
    m_sectorBuffer = deviceManager->getStructuredBuffer<SectorData>(m_game->m_map.m_sectors.size(), m_sectorData.data());

    m_camera = m_scene.addGameObject();
    auto cameraComponent = m_camera->addComponent<CameraComponent>();
    cameraComponent->setFOV(90.f);
    cameraComponent->setFOVAspectRatio(1.6f);
    cameraComponent->resize(App::get()->getWindow()->getResolution());

    std::vector<doom::Mobj*> mobjs;
    for (auto& mobj : m_game->m_mobjList) {
        if(mobj->isTeleportDestination()) continue;
        else if(auto player = dyn_cast<doom::Player>(mobj)) {
            if(m_game->getPlayerID(player.get()) != -1) continue;
        }
        mobjs.push_back(mobj.get());
    }

    m_sceneRenderer.m_pass->createInstanceGroups(mobjs, m_game.get(), m_sectorBuffer);

    m_game->m_addMobjCallback = [&](doom::Mobj* mobj) {
        m_sceneRenderer.m_pass->getGroups().back().m_mobjs.push_back({mobj});
    };

    m_game->m_removeMobjCallback = [&](doom::Mobj* mobj) {
        for(auto rit = m_sceneRenderer.m_pass->getGroups().rbegin(); rit != m_sceneRenderer.m_pass->getGroups().rend(); rit++) {
            auto& group = *rit;

            auto it = std::find_if(group.m_mobjs.begin(), group.m_mobjs.end(), [mobj](MobjData& data) {return data.m_mobj == mobj;});
            if(it != group.m_mobjs.end()) {
                int64_t index = std::distance(group.m_mobjs.begin(), it);
                group.m_mobjs.erase(group.m_mobjs.begin() + index);
                group.m_instances.erase(group.m_instances.begin() + index);
                break;
            }
        }
    };

    doom::Player* player = m_game->m_playerInfo[m_game->m_displayPlayer].m_player;
    {
        m_pspriteWp = m_scene.addGameObject();
        m_pspriteWp->addComponent<MeshRenderer>();
        auto ps = m_pspriteWp->addComponent<PspriteComponent>();
        ps->setup(player, doom::PsprNum::ps_weapon, m_sectorBuffer);
        m_camera->getTransform().addChild(&m_pspriteWp->getTransform());
        m_pspriteWp->getTransform().setPosition({0, -0.30f, 0.8f});
        m_pspriteWp->getTransform().setEulerAngles({0, 180, 0});
        ps->saveBasePosition();
    }
    {
        m_pspriteFl = m_scene.addGameObject();
        m_pspriteFl->addComponent<MeshRenderer>();
        auto ps = m_pspriteFl->addComponent<PspriteComponent>();
        ps->setup(player, doom::PsprNum::ps_weapon, m_sectorBuffer);
        m_camera->getTransform().addChild(&m_pspriteFl->getTransform());
        m_pspriteFl->getTransform().setPosition({0, -0.30f, 0.79f});
        m_pspriteFl->getTransform().setEulerAngles({0, 180, 0});
        ps->saveBasePosition();
    }

    Mesher mesher(m_map, m_game->m_map, m_sectorBuffer);

    // for(size_t i = 0; i < m_map.m_sectors.size(); i++) {
    //     m_shapes.push_back(mesher.detectShapesNew(i));
    // }

    OptimizedWalls walls = mesher.generateWalls();
    std::vector<GroundResult> ground = mesher.generateGround();

    for (const auto& meshRes : ground) {
        auto staticMesh = m_scene.addGameObject();
        auto meshRenderer = staticMesh->addComponent<MeshRenderer>();
        meshRenderer->setMesh(meshRes.m_mesh);
        meshRenderer->setMaterial(meshRes.m_material);
        auto plane = staticMesh->addComponent<PlaneComponent>();
        plane->setReferenceSector(m_game->m_map.m_sectors[meshRes.m_sector], meshRes.m_ceiling);
    }

    for (const auto& meshRes : walls.m_walls) {
        auto staticMesh = m_scene.addGameObject();
        auto meshRenderer = staticMesh->addComponent<MeshRenderer>();
        meshRenderer->setMesh(meshRes.m_mesh);
        meshRenderer->setMaterial(meshRes.m_material);
    }

    for (auto& splitPair : walls.m_splits) {
        m_game->m_map.m_sectors[splitPair.first].m_split = splitPair.second;
    }
}

void DoomLayer::update() {
    auto& input = App::get()->getInput();

    double dt = std::min(App::get()->getDeltaTime(), 0.25);
    m_doomAccumulator += dt;

    size_t ticks = 0;
    while (m_doomAccumulator >= DOOM_DT && ticks < 5) {
        m_game->tick(m_canMove);
        m_doomAccumulator -= DOOM_DT;
        ticks++;
    }

    double frac = m_doomAccumulator / DOOM_DT;
    frac = std::clamp(frac, 0.0, 1.0);

    if (m_doomAccumulator >= DOOM_DT) {
        m_doomAccumulator = std::fmod(m_doomAccumulator, DOOM_DT);
    }

    m_game->interpolateView(m_game->m_playerInfo[m_game->m_displayPlayer].m_player, m_game->getTimeFrac(frac));

    if (input.isMousePressed(MouseButton::Four)) {
        m_game->m_verticalMouseMovement = !m_game->m_verticalMouseMovement;
    }
    if (input.isKeyPressed(Key::Backslash)) {
        m_game->m_freeAim = !m_game->m_freeAim;
    }

    doom::Player* pl = m_game->m_playerInfo[m_game->m_consolePlayer].m_player;
    if (pl && input.isKeyPressed(Key::B)) {
        bool noclip = pl->cheats & doom::CF_NOCLIP;
        if (!noclip)
            pl->cheats |= doom::CF_NOCLIP;
        else
            pl->cheats &= ~doom::CF_NOCLIP;
    }

    ankerl::unordered_dense::set<DoomMesh*> resendMeshes;
    for (auto& sector : m_game->m_dirtyHeightSectors) {
        SectorData& data = m_sectorData[sector->m_sectorIndex];
        data.m_floorHeight = sector->floorheight.toFloat();
        data.m_ceilingHeight = sector->ceilingheight.toFloat();
        sector->m_split.recalculate();
        for(auto& mesh : sector->m_split.m_affectedMeshes) {
            resendMeshes.insert(mesh.get());
        }
    }

    for (auto& mesh : resendMeshes) {
        mesh->updateVertices();
    }

    for (auto& sector : m_game->m_dirtyOffsetSectors) {
        SectorData& data = m_sectorData[sector->m_sectorIndex];
        data.m_floorOffset = {sector->floor_xoffs.toFloat() / 64.f, -sector->floor_yoffs.toFloat() / 64.f};
        data.m_ceilingOffset = {sector->ceiling_xoffs.toFloat() / 64.f, -sector->ceiling_yoffs.toFloat() / 64.f};
    }

    if(!m_game->m_dirtyHeightSectors.empty() || !m_game->m_dirtyOffsetSectors.empty()) {
        m_sectorBuffer.write(App::get()->getDeviceManager()->getCommandList(), m_sectorData.data(), m_sectorData.size() * sizeof(SectorData));
    }

    m_game->m_dirtyHeightSectors.clear();
    m_game->m_dirtyOffsetSectors.clear();

    auto& tr = m_camera->getTransform();
    tr.setPosition({m_game->m_viewX.toFloat(), m_game->m_viewZ.toFloat(), m_game->m_viewY.toFloat()});

    float yAng = (90.f - (float)(m_game->m_viewAngle.m_value>>doom::ANGLETOFINESHIFT) * 360.f / doom::FINEANGLES);
    float xAng = ((float)(m_game->m_viewPitch.m_value>>doom::ANGLETOFINESHIFT) * 360.f / doom::FINEANGLES);

    tr.setEulerAngles({xAng, yAng, 0});

    if (input.isKeyPressed(Key::Tab)) {
        m_canMove = !m_canMove;

        App::get()->getWindow()->setCursorMode(m_canMove ? CursorMode::Disabled : CursorMode::Visible);
    }

    if (input.isKeyPressed(Key::Escape)) {
        App::get()->setCurrentLayer(std::make_unique<SelectLayer>());
    }

    m_scene.update();

    if (m_resizeRequested) {
        m_camera->getComponent<CameraComponent>()->resize({m_viewportSize.x, m_viewportSize.y});
        m_sceneRenderer.resize({m_viewportSize.x, m_viewportSize.y});
        m_resizeRequested = false;
    }
}

void DoomLayer::draw() {
    m_sceneRenderer.draw();
}

void DoomLayer::gui() {
    ImGui::Begin("Performance");
    ImGui::Text("%.3f ms/frame (%.1f FPS)", 1000.0f / ImGui::GetIO().Framerate, ImGui::GetIO().Framerate);
    ImGui::End();

    if (!m_canMove) {
        ImGui::Begin("Settings");
        doom::Player* pl = m_game->m_playerInfo[m_game->m_consolePlayer].m_player;
        if (pl) {
            bool noclip = pl->cheats & doom::CF_NOCLIP;
            if (ImGui::Checkbox("Noclip", &noclip)) {
                if (noclip)
                    pl->cheats |= doom::CF_NOCLIP;
                else
                    pl->cheats &= ~doom::CF_NOCLIP;
            }

            if (ImGui::Button("Give Weapons")) {
                for (bool& b : pl->weaponowned)
                    b = true;

                for (int& num : pl->ammo) {
                    num = INT_MAX;
                }
            }
        }

        auto window = App::get()->getWindow();
        if (ImGui::Button("Toggle Fullscreen"))
            window->setFullscreen(!window->isFullscreen());
        ImGui::End();
    }

    // m_mapCanvas.draw(m_game.get(), {m_camera->getTransform().getPosition().x, m_camera->getTransform().getPosition().z});

    ImGui::Begin("Viewport");
    ImVec2 viewportSize = ImGui::GetContentRegionAvail();
    ImGui::Image(m_sceneRenderer.getOutput().Get(), viewportSize);
    if ((viewportSize.x != m_viewportSize.x || viewportSize.y != m_viewportSize.y) &&
        !ImGui::IsMouseDragging(ImGuiMouseButton_Left) && viewportSize.x > 0 && viewportSize.y > 0) {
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