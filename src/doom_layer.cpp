#include "doom_layer.hpp"
#include "doom/angle.hpp"
#include "doom/defs.hpp"
#include "doom/player.hpp"
#include "doom/sounds.hpp"
#include "engine/core/app.hpp"
#include "engine/core/window.hpp"
#include "engine/render/renderer.hpp"
#include "mesher.hpp"
#include "shaders.hpp"
#include "utils.hpp"
#include "wad_manager.hpp"

#include <algorithm>
#include <imgui.h>
#include <ankerl/unordered_dense.h>
#include <iterator>

using namespace doom;

void DoomLayer::onInit() {
    WadManager::get()->getPalettesTexture();
    WadManager::get()->getColormapTexture();

    m_game = std::make_unique<DoomGame>();
    m_game->m_compLevel = (CompLevel)m_args.complevel;
    m_game->m_skillInfo = m_game->m_skillInfos[m_args.skill];

    if (!m_args.demos.empty()) {
        m_game->m_demoManager.loadDemo(m_args.demos.back());
    }

    Renderer* r = App::get()->getRenderer();
    auto fbi = r->getFramebuffer()->getFramebufferInfo();
    m_viewportSize = {fbi.width, fbi.height};
    m_resizeRequested = true;
    r->addResizeCallback([&](glm::vec2 size) {
        m_viewportSize = size;
        m_resizeRequested = true;
    });

    m_doomCamera.setFOV(90.f);
    m_doomCamera.setFOVAspectRatio(1.6f);
    m_doomCamera.resize(App::get()->getWindow()->getResolution());

    if (std::filesystem::exists("robotomono-regular.ttf")) {
        auto& io = ImGui::GetIO();
        m_bigFont = io.Fonts->AddFontFromFileTTF("robotomono-regular.ttf", 30.0f);
        io.Fonts->Build();
    }

    m_musicManager = std::make_unique<MusicManager>();

    if (!m_args.demos.empty()) {
        m_game->m_rng.clear();
        m_game->m_demoPlayback = true;
        m_game->m_skillInfo = m_game->m_skillInfos[m_game->m_demoManager.m_skill];
        loadMap(m_game->m_demoManager.m_episode, m_game->m_demoManager.m_map);
        return;
    } else {
        switch (WadManager::get()->determineGameMode()) {
        case shareware:
        case registered:
        case retail: {
            if (m_args.warpEpisode && m_args.warpMap) {
                loadMap(m_args.warpEpisode.value(), m_args.warpMap.value());
                return;
            }
            startMusic(MusicEnum::mus_intro);
            break;
        }
        case commercial: {
            if (m_args.warpMap) {
                loadMap(1, m_args.warpMap.value());
                return;
            }
            startMusic(MusicEnum::mus_dm2ttl);
            break;
        }
        case indetermined:
            break;
        }
    }
}

void DoomLayer::update() {
    auto& input = App::get()->getInput();

    double dt = std::min(App::get()->getDeltaTime(), 0.25);
    m_doomAccumulator += dt;

    size_t ticks = 0;
    while (m_doomAccumulator >= DOOM_DT && ticks < 5) {
        switch (m_game->m_gameState) {
        case GameState::GS_LEVEL:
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
                    App::get()->getDeviceManager()->getDevice()->writeDescriptorTable(
                        WadManager::get()->getTextureTable(), item);
                }
            }
            break;
        default:
            m_game->m_input.update();
            break;
        }

        m_doomAccumulator -= DOOM_DT;
        ticks++;
    }

    double frac = m_doomAccumulator / DOOM_DT;
    frac = std::clamp(frac, 0.0, 1.0);

    if (m_doomAccumulator >= DOOM_DT) {
        m_doomAccumulator = std::fmod(m_doomAccumulator, DOOM_DT);
    }

    if (m_game->m_gameState == GS_LEVEL) {
        if (input.isMousePressed(MouseButton::Four)) {
            m_game->m_verticalMouseMovement = !m_game->m_verticalMouseMovement;
        }

        if (input.isKeyPressed(Key::Backslash)) {
            m_game->m_freeAim = !m_game->m_freeAim;
        } else if (input.isKeyPressed(Key::Kp_add)) {
            loadMap(*m_map);
        } else if (input.isKeyPressed(Key::Escape)) {
            m_game->m_gameState = GS_DEFAULT;
            m_sceneRenderer = nullptr;
            App::get()->getWindow()->setCursorMode(CursorMode::Visible);
            m_musicManager->stopSong();
            m_musicManager->unregisterSong();
            m_prevEpisode = -1;
            m_prevMap = -1;
        } else if (input.isKeyPressed(Key::Tab)) {
            m_canMove = !m_canMove;
            App::get()->getWindow()->setCursorMode(m_canMove ? CursorMode::Disabled : CursorMode::Visible);
        }

        Player* pl = m_game->m_playerInfo[m_game->m_consolePlayer].m_player;
        if (pl && input.isKeyPressed(Key::B)) {
            m_game->m_cheatsManager.noclip();
        }

        m_game->interpolateView(m_game->m_playerInfo[m_game->m_displayPlayer].m_player, m_game->getTimeFrac(frac));
        updateWallHeigts();
        updateSectorData();
        updateSidedefData();

        m_game->m_dirtyHeightSectors.clear();
        m_game->m_dirtyOtherSectors.clear();
        m_game->m_dirtySidedefs.clear();

        auto& tr = m_doomCamera.getTransform();
        tr.setPosition({m_game->m_viewX.toFloat(), m_game->m_viewZ.toFloat(), m_game->m_viewY.toFloat()});

        float yAng = (90.f - (float)(m_game->m_viewAngle.m_value >> ANGLETOFINESHIFT) * 360.f / FINEANGLES);
        float xAng = ((float)(m_game->m_viewPitch.m_value >> ANGLETOFINESHIFT) * 360.f / FINEANGLES);

        tr.setEulerAngles({xAng, yAng, 0});
    }

    if (input.isKeyHeld(Key::Left_alt) && input.isKeyPressed(Key::Enter)) {
        App::get()->getWindow()->setFullscreen(!App::get()->getWindow()->isFullscreen());
    }

    m_doomCamera.update();

    if (m_resizeRequested) {
        if (m_sceneRenderer)
            m_sceneRenderer->resize({m_viewportSize.x, m_viewportSize.y});
        m_doomCamera.resize({m_viewportSize.x, m_viewportSize.y});
        m_resizeRequested = false;
    }
}

void DoomLayer::draw() {
    if (m_sceneRenderer)
        m_sceneRenderer->draw(m_doomCamera.getCamera());
}

void DoomLayer::gui() {
    ImGuiViewport* viewport = ImGui::GetMainViewport();

    char buffer[64];
    snprintf(buffer,
             sizeof(buffer),
             "%.3f ms/frame (%.1f FPS)",
             1000.0f / ImGui::GetIO().Framerate,
             ImGui::GetIO().Framerate);
    ImVec2 ts = ImGui::CalcTextSize(buffer);
    ImGui::GetForegroundDrawList()->AddText(
        ImVec2(viewport->Pos.x + viewport->Size.x - ts.x - 10, viewport->Pos.y + 10), IM_COL32(0, 255, 0, 255), buffer);

    if (m_game->m_gameState == GS_LEVEL) {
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

        const Player* p = m_game->m_playerInfo[m_game->m_displayPlayer].m_player;

        if (p) {
            if (m_bigFont)
                ImGui::PushFont(m_bigFont);
            auto* draw = ImGui::GetForegroundDrawList();

            const float padding = 20.0f;
            const float lineHeight = ImGui::GetTextLineHeight();

            float x = viewport->Pos.x + padding;
            float y = viewport->Pos.y + viewport->Size.y - padding - lineHeight * 7;

            // Health
            {
                char buf[32];
                snprintf(buf, sizeof(buf), "HP %d%%", p->health);

                draw->AddText(ImVec2(x, y), IM_COL32(0, 255, 0, 255), buf);
            }

            // Armor
            {
                char buf[32];
                snprintf(buf, sizeof(buf), "ARM %d%%", p->armorpoints[0]);

                draw->AddText(ImVec2(x + 120, y), IM_COL32(0, 180, 255, 255), buf);
            }

            y += lineHeight * 2;

            // Ammo
            {
                char buf[64];

                snprintf(buf, sizeof(buf), "Bullets %d", p->ammo[am_clip]);
                draw->AddText(ImVec2(x, y), IM_COL32_WHITE, buf);
                y += lineHeight;

                snprintf(buf, sizeof(buf), "Shells  %d", p->ammo[am_shell]);
                draw->AddText(ImVec2(x, y), IM_COL32_WHITE, buf);
                y += lineHeight;

                snprintf(buf, sizeof(buf), "Rockets %d", p->ammo[am_misl]);
                draw->AddText(ImVec2(x, y), IM_COL32_WHITE, buf);
                y += lineHeight;

                snprintf(buf, sizeof(buf), "Cells   %d", p->ammo[am_cell]);
                draw->AddText(ImVec2(x, y), IM_COL32_WHITE, buf);
            }

            y += lineHeight * 1.5f;

            // Keys
            draw->AddText(ImVec2(x, y), IM_COL32_WHITE, "Keys:");

            float keyX = x + ImGui::CalcTextSize("Keys:").x + 10.0f;

            if (p->cards[it_bluecard]) {
                draw->AddText(ImVec2(keyX, y), IM_COL32(0, 0, 255, 255), "[B]");
                keyX += ImGui::CalcTextSize("[B]").x + 5.0f;
            }

            if (p->cards[it_yellowcard]) {
                draw->AddText(ImVec2(keyX, y), IM_COL32(255, 255, 0, 255), "[Y]");
                keyX += ImGui::CalcTextSize("[Y]").x + 5.0f;
            }

            if (p->cards[it_redcard]) {
                draw->AddText(ImVec2(keyX, y), IM_COL32(255, 0, 0, 255), "[R]");
            }
            if (m_bigFont)
                ImGui::PopFont();
        }
    } else if (m_game->m_gameState == GS_DEFAULT) {
        ImGui::SetNextWindowPos(viewport->Pos);
        ImGui::SetNextWindowSize(viewport->Size);
        ImGui::SetNextWindowViewport(viewport->ID);

        ImGuiWindowFlags flags = ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoCollapse;
        ImGui::Begin("Map selection", nullptr, flags);

        static const char* items[]{"Enabled", "Adaptive", "Mailbox", "Disabled"};
        if (ImGui::Combo("VSync", &m_guiVsync, items, 4)) {
            App::get()->setVsyncMode((VsyncMode)(m_guiVsync + 1));
        }

        if (ImGui::InputInt("FPS Limit", &m_guiFPSLimit)) {
            App::get()->setTargetFPS(m_guiFPSLimit);
        }

        if (m_game->m_gameMode != doom::commercial) {
            ImGui::InputInt("Episode", &m_guiEpisode);
        }
        ImGui::InputInt("Map", &m_guiMap);
        if (ImGui::Button("Play!")) {
            loadMap(m_guiEpisode, m_guiMap);
        }
        ImGui::End();
    }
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

void DoomLayer::loadMap(int episode, int map) {
    m_map = WadManager::get()->getMap(episode, map);
    if (!m_map) {
        throw std::runtime_error("Cannot find map");
    }
    if (!m_map->isLoaded())
        WadManager::get()->loadMap(*m_map);
    loadMap(*m_map);
}

void DoomLayer::loadMap(wad::Map& map) {
    m_game->m_addMobjCallback = nullptr;
    m_game->m_removeMobjCallback = nullptr;
    m_game->m_dirtyHeightSectors.clear();
    m_game->m_dirtyOtherSectors.clear();
    m_game->m_dirtySidedefs.clear();

    m_game->loadMap(map);
    m_game->m_gameState = GameState::GS_LEVEL;

    auto deviceManager = App::get()->getDeviceManager();

    m_sectorData.clear();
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
        // m_sectorData.emplace_back(m_game->m_map.getFloorLightLevel(&sector),
        //                           m_game->m_map.getCeilingLightLevel(&sector),
        //                           floorpic,
        //                           ceilingpic,
        //                           heightsec.floorheight.toFloat(),
        //                           heightsec.ceilingheight.toFloat(),
        //                           heightsec.floorheight.toFloat(),
        //                           heightsec.ceilingheight.toFloat());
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

    std::vector<Mobj*> mobjs;
    for (auto& mobj : m_game->m_mobjList) {
        if (mobj->isTeleportDestination())
            continue;
        else if (auto player = dyn_cast<Player>(mobj)) {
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
    m_sceneRenderer->resize({m_viewportSize.x, m_viewportSize.y});
    m_sceneRenderer->m_pass->createInstanceGroups(mobjs, m_game.get());

    m_game->m_addMobjCallback = [&](Mobj* mobj) {
        m_sceneRenderer->m_pass->getGroups().back().m_mobjs.push_back({mobj});
    };

    m_game->m_removeMobjCallback = [&](Mobj* mobj) {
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

    if (map.getEpisode() != m_prevEpisode || map.getMapNumber() != m_prevMap) {
        m_prevEpisode = map.getEpisode();
        m_prevMap = map.getMapNumber();
        startMusic(mapMusic(map.getEpisode(), map.getMapNumber()));
    }
    App::get()->getWindow()->setCursorMode(m_canMove ? CursorMode::Disabled : CursorMode::Visible);
}

void DoomLayer::startMusic(MusicEnum music) {
    m_musicManager->stopSong();
    m_musicManager->unregisterSong();

    if (music == mus_None)
        return;

    auto& info = m_game->m_music[music];
    std::string name = "D_" + std::string(info.name);
    std::string nameUpper = name;
    std::transform(name.begin(), name.end(), nameUpper.begin(), ::toupper);
    info.data = WadManager::get()->getLumpData(nameUpper);
    if (info.data.empty())
        return;

    m_musicManager->registerSong(info.data.data(), info.data.size());
    m_musicManager->playSong(1);
}

static inline int WRAP(int i, int w) {
    while (i < 0)
        i += w;

    return i % w;
}

MusicEnum DoomLayer::mapMusic(int episode, int map) {
    MusicEnum ret = mus_None;

    if (m_game->m_gameMode == commercial)
        ret = (MusicEnum)(mus_runnin + WRAP(map - 1, DOOM_MUSINFO - mus_runnin));
    else {
        static const int spmus[] = {
            mus_e3m4, mus_e3m2, mus_e3m3, mus_e1m5, mus_e2m7, mus_e2m4, mus_e2m6, mus_e2m5, mus_e1m9};

        if (m_game->isHeretic())
            ret =
                (MusicEnum)(heretic_mus_e1m1 + WRAP((episode - 1) * 9 + map - 1, HERETIC_NUMMUSIC - heretic_mus_e1m1));
        else if (episode < 4)
            ret = (MusicEnum)(mus_e1m1 + WRAP((episode - 1) * 9 + map - 1, mus_runnin - mus_e1m1));
        else
            ret = (MusicEnum)(spmus[WRAP(map - 1, 9)]);
    }
    return ret;
}