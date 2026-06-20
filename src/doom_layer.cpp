#include "doom_layer.hpp"
#include "doom/angle.hpp"
#include "doom/player.hpp"
#include "engine/core/app.hpp"
#include "engine/core/window.hpp"
#include "mesher.hpp"
#include "select_layer.hpp"
#include "shaders.hpp"
#include "utils.hpp"
#include "wad/wad.hpp"
#include "wad_manager.hpp"

#include <algorithm>
#include <imgui.h>
#include <ankerl/unordered_dense.h>
#include <iterator>

DoomLayer::DoomLayer(const wad::Map& map, int compLevel)
    : m_map(map), m_compLevel(std::clamp(compLevel, 0, doom::CompLevel::MAX_COMPATIBILITY_LEVEL - 1)) {}

void DoomLayer::onInit() {
    WadManager::get()->getPalettesTexture();
    WadManager::get()->getColormapTexture();

    m_game = std::make_unique<doom::DoomGame>((doom::CompLevel)m_compLevel);
    m_game->loadMap(m_map);

    auto deviceManager = App::get()->getDeviceManager();

    m_sectorData.reserve(m_game->m_map.m_sectors.size());
    for (auto& sector : m_game->m_map.m_sectors) {
        auto& heightsec = sector.heightsec == -1 ? sector : m_game->m_map.m_sectors[sector.heightsec];

        uint32_t floorpic = sector.floorpic.m_textureTableIndex;
        uint32_t ceilingpic = sector.ceilingpic.m_textureTableIndex;
        if (utils::isSky(sector.floorpic.m_name)) {
            floorpic = utils::tryGetFloorSkyLine(m_game->m_map, &sector, sector.floorpic.m_name).m_textureTableIndex;
        }
        if (utils::isSky(sector.ceilingpic.m_name)) {
            ceilingpic =
                utils::tryGetCeilingSkyLine(m_game->m_map, &sector, sector.ceilingpic.m_name).m_textureTableIndex;
        }
        m_sectorData.emplace_back(m_game->m_map.getFloorLightLevel(&sector),
                                  m_game->m_map.getCeilingLightLevel(&sector),
                                  floorpic,
                                  ceilingpic,
                                  heightsec.floorheight.toFloat(),
                                  heightsec.ceilingheight.toFloat(),
                                  heightsec.floorheight.toFloat(),
                                  heightsec.ceilingheight.toFloat());
    }
    m_sectorBuffer = deviceManager->getStructuredBuffer<SectorData>(m_sectorData.size(), m_sectorData.data());

    m_sidedefData.resize(m_game->m_map.m_sidedefs.size());

    for (size_t i = 0; i < m_game->m_map.m_sidedefs.size(); i++) {
        auto& side = m_game->m_map.m_sidedefs[i];
        m_sidedefData[i] = {side.toptexture.m_textureTableIndex,
                            side.midtexture.m_textureTableIndex,
                            side.bottomtexture.m_textureTableIndex,
                            side.textureoffset.toFloat(),
                            side.rowoffset.toFloat()};
    }

    Mesher mesher(m_game->m_map, m_sectorBuffer);
    OptimizedWalls walls = mesher.generateWalls(m_sidedefData);
    std::vector<GroundResult> ground = mesher.generateGround();

    m_sidedefBuffer = deviceManager->getStructuredBuffer<SidedefData>(m_sidedefData.size(), m_sidedefData.data());

    m_doomCamera.setFOV(90.f);
    m_doomCamera.setFOVAspectRatio(1.6f);
    m_doomCamera.resize(App::get()->getWindow()->getResolution());

    std::vector<doom::Mobj*> mobjs;
    for (auto& mobj : m_game->m_mobjList) {
        if (mobj->isTeleportDestination())
            continue;
        else if (auto player = dyn_cast<doom::Player>(mobj)) {
            if (m_game->getPlayerID(player.get()) != -1)
                continue;
        }
        mobjs.push_back(mobj.get());
    }

    std::vector<std::shared_ptr<DoomMesh>> allMeshes;
    allMeshes.reserve(ground.size() + walls.m_walls.size());
    for (const auto& meshRes : ground)
        allMeshes.push_back(meshRes.m_mesh);
    for (const auto& meshRes : walls.m_walls)
        allMeshes.push_back(meshRes.m_mesh);

    m_sceneRenderer = std::make_unique<DoomSceneRenderer>(allMeshes, *this);
    m_sceneRenderer->m_pass->createInstanceGroups(mobjs, m_game.get());

    m_game->m_addMobjCallback = [&](doom::Mobj* mobj) {
        m_sceneRenderer->m_pass->getGroups().back().m_mobjs.push_back({mobj});
    };

    m_game->m_removeMobjCallback = [&](doom::Mobj* mobj) {
        for (auto rit = m_sceneRenderer->m_pass->getGroups().rbegin();
             rit != m_sceneRenderer->m_pass->getGroups().rend();
             rit++) {
            auto& group = *rit;

            auto it = std::find_if(
                group.m_mobjs.begin(), group.m_mobjs.end(), [mobj](MobjData& data) { return data.m_mobj == mobj; });
            if (it != group.m_mobjs.end()) {
                int64_t index = std::distance(group.m_mobjs.begin(), it);
                group.m_mobjs.erase(group.m_mobjs.begin() + index);
                group.m_instances.erase(group.m_instances.begin() + index);
                break;
            }
        }
    };

    for (auto& splitPair : walls.m_splits) {
        m_game->m_map.m_sectors[splitPair.first].m_split = splitPair.second;
    }

    Renderer* r = App::get()->getRenderer();
    auto fbi = r->getFramebuffer()->getFramebufferInfo();
    m_viewportSize = {fbi.width, fbi.height};
    m_resizeRequested = true;
    r->addResizeCallback([&](glm::vec2 size) {
        m_viewportSize = size;
        m_resizeRequested = true;
    });
}

void DoomLayer::update() {
    auto& input = App::get()->getInput();

    double dt = std::min(App::get()->getDeltaTime(), 0.25);
    m_doomAccumulator += dt;

    size_t ticks = 0;
    while (m_doomAccumulator >= DOOM_DT && ticks < 5) {
        m_game->tick(m_canMove);

        // Animate flats and textures globally
        for (auto& anim : WadManager::get()->getAnimationList()) {
            for (size_t i = 0; i < anim.m_frames.size(); i++) {
                int pic = ((m_game->m_playManager.m_levelTime / anim.m_speed + i) % anim.m_frames.size());
                if (pic == anim.m_previousFrames[i])
                    continue;
                anim.m_previousFrames[i] = pic;
                const LumpTexture& tex = anim.m_frames[i];
                const LumpTexture& newTex = anim.m_frames[pic];
                nvrhi::BindingSetItem item =
                    nvrhi::BindingSetItem::Texture_SRV(tex.m_textureTableIndex, newTex.m_texture->getHandle());
                App::get()->getDeviceManager()->getDevice()->writeDescriptorTable(WadManager::get()->getTextureTable(),
                                                                                  item);
            }
        }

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
    if(input.isKeyPressed(Key::Home)) {
        App::get()->addLayer(std::make_unique<DoomLayer>(m_map, m_compLevel));
        App::get()->removeLayer(this);
    }

    doom::Player* pl = m_game->m_playerInfo[m_game->m_consolePlayer].m_player;
    if (pl && input.isKeyPressed(Key::B)) {
        m_game->m_cheatsManager.noclip();
    }

    updateWallHeigts();
    updateSectorData();
    updateSidedefData();

    m_game->m_dirtyHeightSectors.clear();
    m_game->m_dirtyOtherSectors.clear();
    m_game->m_dirtySidedefs.clear();

    auto& tr = m_doomCamera.getTransform();
    tr.setPosition({m_game->m_viewX.toFloat(), m_game->m_viewZ.toFloat(), m_game->m_viewY.toFloat()});

    float yAng = (90.f - (float)(m_game->m_viewAngle.m_value >> doom::ANGLETOFINESHIFT) * 360.f / doom::FINEANGLES);
    float xAng = ((float)(m_game->m_viewPitch.m_value >> doom::ANGLETOFINESHIFT) * 360.f / doom::FINEANGLES);

    tr.setEulerAngles({xAng, yAng, 0});

    if (input.isKeyPressed(Key::Tab)) {
        m_canMove = !m_canMove;

        App::get()->getWindow()->setCursorMode(m_canMove ? CursorMode::Disabled : CursorMode::Visible);
    }

    if (input.isKeyPressed(Key::Escape)) {
        App::get()->addLayer(std::make_unique<SelectLayer>());
        App::get()->removeLayer(this);
    }

    m_doomCamera.update();

    if (m_resizeRequested) {
        m_doomCamera.resize({m_viewportSize.x, m_viewportSize.y});
        m_sceneRenderer->resize({m_viewportSize.x, m_viewportSize.y});
        m_resizeRequested = false;
    }
}

void DoomLayer::draw() {
    m_sceneRenderer->draw(m_doomCamera.getCamera());
}

void DoomLayer::gui() {
    ImGui::Begin("Performance");
    ImGui::Text("%.3f ms/frame (%.1f FPS)", 1000.0f / ImGui::GetIO().Framerate, ImGui::GetIO().Framerate);
    ImGui::End();

    if (!m_canMove) {
        ImGui::Begin("Settings");
        if (ImGui::Button("Massacre")) {
            m_game->m_cheatsManager.massacre();
        }

        if (ImGui::Button("Give Weapons")) {
            m_game->m_cheatsManager.kfa();
        }

        if (ImGui::Button("Noclip")) {
            m_game->m_cheatsManager.noclip();
        }

        auto window = App::get()->getWindow();
        if (ImGui::Button("Toggle Fullscreen"))
            window->setFullscreen(!window->isFullscreen());
        ImGui::End();
    }

    const doom::Player* p = m_game->m_playerInfo[m_game->m_displayPlayer].m_player;

    if (p && ImGui::Begin("HUD")) {
        ImGui::TextColored(ImVec4(0.0f, 1.0f, 0.0f, 1.0f), "HP %d%%", p->health);

        ImGui::SameLine();

        ImGui::TextColored(ImVec4(0.0f, 0.7f, 1.0f, 1.0f), "ARM %d%%", p->armorpoints[0]);

        if (ImGui::BeginTable("ammo", 2)) {
            ImGui::TableNextRow();
            ImGui::TableNextColumn();
            ImGui::Text("Bullets");
            ImGui::TableNextColumn();
            ImGui::Text("%d", p->ammo[doom::am_clip]);

            ImGui::TableNextRow();
            ImGui::TableNextColumn();
            ImGui::Text("Shells");
            ImGui::TableNextColumn();
            ImGui::Text("%d", p->ammo[doom::am_shell]);

            ImGui::TableNextRow();
            ImGui::TableNextColumn();
            ImGui::Text("Rockets");
            ImGui::TableNextColumn();
            ImGui::Text("%d", p->ammo[doom::am_misl]);

            ImGui::TableNextRow();
            ImGui::TableNextColumn();
            ImGui::Text("Cells");
            ImGui::TableNextColumn();
            ImGui::Text("%d", p->ammo[doom::am_cell]);

            ImGui::EndTable();
        }

        ImGui::Text("Keys:");
        if (p->cards[doom::it_bluecard])
            ImGui::SameLine(), ImGui::TextColored({0, 0, 1, 1}, "[B]");
        if (p->cards[doom::it_yellowcard])
            ImGui::SameLine(), ImGui::TextColored({1, 1, 0, 1}, "[Y]");
        if (p->cards[doom::it_redcard])
            ImGui::SameLine(), ImGui::TextColored({1, 0, 0, 1}, "[R]");
    }
    ImGui::End();
}

void DoomLayer::updateWallHeigts() {
    ankerl::unordered_dense::set<DoomMesh*> resendMeshes;
    for (auto* sector : m_game->m_dirtyHeightSectors) {
        auto* heightsec = sector->heightsec == -1 ? sector : &m_game->m_map.m_sectors[sector->heightsec];
        SectorData& data = m_sectorData[sector->m_sectorIndex];
        data.m_floorHeight = heightsec->floorheight.toFloat();
        data.m_ceilingHeight = heightsec->ceilingheight.toFloat();
        sector->m_split.recalculate();
        for (auto& mesh : sector->m_split.m_affectedMeshes) {
            resendMeshes.insert(mesh.get());
        }
    }

    for (auto* mesh : resendMeshes) {
        mesh->updateVertices();
    }
}

void DoomLayer::updateSectorData() {
    for (auto* sector : m_game->m_dirtyOtherSectors) {
        SectorData& data = m_sectorData[sector->m_sectorIndex];
        data.m_floorOffset = {sector->floor_xoffs.toFloat(), -sector->floor_yoffs.toFloat()};
        data.m_ceilingOffset = {sector->ceiling_xoffs.toFloat(), -sector->ceiling_yoffs.toFloat()};
        data.m_lightLevelFloor = m_game->m_map.getFloorLightLevel(sector);
        data.m_lightLevelCeiling = m_game->m_map.getCeilingLightLevel(sector);
        data.m_floorPic = sector->floorpic.m_textureTableIndex;
        data.m_ceilingPic = sector->ceilingpic.m_textureTableIndex;
    }

    if (!m_game->m_dirtyHeightSectors.empty() || !m_game->m_dirtyOtherSectors.empty()) {
        m_sectorBuffer.write(App::get()->getDeviceManager()->getCommandList(),
                             m_sectorData.data(),
                             m_sectorData.size() * sizeof(SectorData));
    }
}

void DoomLayer::updateSidedefData() {
    for (auto* sidedef : m_game->m_dirtySidedefs) {
        SidedefData& data = m_sidedefData[sidedef->m_index];
        data.m_topTexture = sidedef->toptexture.m_textureTableIndex;
        data.m_middleTexture = sidedef->midtexture.m_textureTableIndex;
        data.m_bottomTexture = sidedef->bottomtexture.m_textureTableIndex;
        data.m_xOffset = sidedef->textureoffset.toFloat();
        data.m_yOffset = sidedef->rowoffset.toFloat();
    }

    if (!m_game->m_dirtySidedefs.empty()) {
        m_sidedefBuffer.write(App::get()->getDeviceManager()->getCommandList(),
                              m_sidedefData.data(),
                              m_sidedefData.size() * sizeof(SidedefData));
    }
}
