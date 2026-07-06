#include "game_session.hpp"
#include "doom/save_deserializer.hpp"
#include "app.hpp"
#include "mesher.hpp"
#include "utils.hpp"

using namespace doom;

GameSession::GameSession(const Args& args) {
    m_game = std::make_unique<DoomGame>();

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
    m_musicManager.emplace(std::span<MusicInfo>(m_game->m_music));
    handleArgs(args);
    setupCheatOverrides();
}

void GameSession::handleArgs(const Args& args) {
    if (args.complevel) m_game->m_compLevel = (CompLevel)args.complevel.value();
    if (args.skill) m_game->m_skillInfo = &m_game->m_skillInfos[args.skill.value()];

    if (auto opt = WadManager::get()->getWadCompLevel()) {
        m_game->m_compLevel = opt.value();
    }

    if (!args.demos.empty()) {
        m_game->m_demoManager.loadDemo(args.demos.back());
        m_game->m_rng.clear();
        m_game->m_demoPlayback = true;
        m_game->m_skillInfo = &m_game->m_skillInfos[m_game->m_demoManager.m_skill];
        loadMap(m_game->m_demoManager.m_episode, m_game->m_demoManager.m_map);
        return;
    } else {
        m_game->m_gameState = GS_DEMOSCREEN;
        switch (WadManager::get()->getGameMode()) {
        case shareware:
        case registered:
        case retail: {
            if (args.warpEpisode && args.warpMap) {
                loadMap(args.warpEpisode.value(), args.warpMap.value());
                return;
            }
            m_musicManager->playSong(MusicEnum::mus_intro);
            break;
        }
        case commercial: {
            if (args.warpMap) {
                loadMap(1, args.warpMap.value());
                return;
            }
            m_musicManager->playSong(MusicEnum::mus_dm2ttl);
            break;
        }
        case indetermined:
            break;
        }
    }
}

void GameSession::loadMap(int episode, int map) {
    loadMap(WadManager::get()->getMap(episode, map));
}

void GameSession::loadMap(wad::Map* map) {
    if (!map) {
        throw std::runtime_error("Cannot find map");
    }
    if (!map->isLoaded()) WadManager::get()->loadMap(*map);
    bool same = m_map == map;
    m_map = map;
    reloadMap();
    if (!same) m_musicManager->playSong(m_map->getEpisode(), m_map->getMapNumber());
}

void GameSession::reloadMap() {
    m_game->m_addMobjCallback = nullptr;
    m_game->m_removeMobjCallback = nullptr;
    m_game->loadMap(*m_map);
    reloadMapInternal();
}

void GameSession::loadFromSave(const std::filesystem::path& path) {
    m_game->m_addMobjCallback = nullptr;
    m_game->m_removeMobjCallback = nullptr;
    SaveDeserializer deserializer(m_game.get());
    deserializer.deserialize(path);
    wad::Map* prev = m_map;
    m_map = WadManager::get()->getMap(m_game->m_map.m_episode, m_game->m_map.m_mapNum);
    reloadMapInternal();
    if (prev != m_map) m_musicManager->playSong(m_map->getEpisode(), m_map->getMapNumber());
}

void GameSession::reloadMapInternal() {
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

    Mesher mesher(m_game->m_map);
    OptimizedWalls walls = mesher.generateWalls(m_sidedefData);
    std::vector<GroundResult> ground = mesher.generateGround();

    m_sidedefBuffer = deviceManager->getStructuredBuffer<SidedefData>(m_sidedefData.size(), m_sidedefData.data());

    std::vector<Mobj*> mobjs;
    for (auto& mobj : m_game->m_mobjList) {
        if (mobj->isTeleportDestination())
            continue;
        else if (mobj->player) {
            if (m_game->getPlayerID(mobj->player) != -1) continue;
        }
        mobjs.push_back(mobj.get());
    }

    std::vector<std::shared_ptr<DoomMesh>> allMeshes;
    allMeshes.reserve(ground.size() + walls.m_walls.size());
    for (const auto& meshRes : ground) allMeshes.push_back(meshRes.m_mesh);
    for (const auto& meshRes : walls.m_walls) allMeshes.push_back(meshRes.m_mesh);

    m_sceneRenderer = std::make_unique<DoomSceneRenderer>(mobjs, allMeshes, m_game.get(), m_sectorBuffer, m_sidedefBuffer);
    m_sceneRenderer->resize({m_viewportSize.x, m_viewportSize.y});

    for (auto& splitPair : walls.m_splits) {
        m_game->m_map.m_sectors[splitPair.first].m_split = splitPair.second;
    }
}

void GameSession::update() {
    double dt = std::min(App::get()->getDeltaTime(), 0.25);
    m_doomAccumulator += dt;

    while (m_doomAccumulator >= DOOM_DT) {
        switch (m_game->m_gameState) {
        case GS_LEVEL:
            if (m_pauseReasons != 0)
                m_game->m_input.update();
            else
                m_game->tick();
            break;
        default:
            m_game->m_input.update();
            break;
        }

        m_game->m_input.getEvents().clear();
        m_doomAccumulator -= DOOM_DT;
    }

    double frac = m_doomAccumulator / DOOM_DT;

    if (m_pauseReasons == 0 && m_game->m_gameState == GS_LEVEL) {
        App::get()->getWindow()->setCursorMode(CursorMode::Disabled);
    } else {
        App::get()->getWindow()->setCursorMode(CursorMode::Visible);
        return;
    }

    auto& input = App::get()->getInput();

    if (input.isKeyPressed(Key::Page_down)) {
        if (wad::Map* map = m_game->m_mapInfoManager.nextMap()) {
            loadMap(map);
        }
    } else if (input.isKeyPressed(Key::Page_up)) {
        if (wad::Map* map = m_game->m_mapInfoManager.prevMap()) {
            loadMap(map);
        }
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

    m_doomCamera.update();

    if (m_resizeRequested) {
        if (m_sceneRenderer) m_sceneRenderer->resize({m_viewportSize.x, m_viewportSize.y});
        m_doomCamera.resize({m_viewportSize.x, m_viewportSize.y});
        m_resizeRequested = false;
    }

    if (input.isMousePressed(MouseButton::Four)) {
        m_game->m_verticalMouseMovement = !m_game->m_verticalMouseMovement;
    }

    if (input.isKeyPressed(Key::Backslash)) {
        m_game->m_freeAim = !m_game->m_freeAim;
    } else if (input.isKeyPressed(Key::Kp_add)) {
        reloadMap();
        if (m_game->m_demoPlayback) {
            m_game->m_demoManager.restartPlayback();
        }
    }
}

void GameSession::draw() {
    if (m_game->m_gameState != GameState::GS_LEVEL) return;

    if (m_sceneRenderer) m_sceneRenderer->draw(m_doomCamera.getCamera());
}

void GameSession::gui() {
    if (m_game->m_gameState != GameState::GS_LEVEL) return;
    const Player* p = m_game->m_playerInfo[m_game->m_displayPlayer].m_player;

    if (!p) return;
    if (m_bigFont) ImGui::PushFont(m_bigFont);
    auto* draw = ImGui::GetForegroundDrawList();

    const float padding = 20.0f;
    const float lineHeight = ImGui::GetTextLineHeight();

    ImGuiViewport* viewport = ImGui::GetMainViewport();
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
    if (m_bigFont) ImGui::PopFont();
}

void GameSession::updateWallHeigts() {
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

void GameSession::updateSectorData() {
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

void GameSession::updateSidedefData() {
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

void GameSession::setupCheatOverrides() {
    //idmus
    m_game->m_cheatsManager.m_cheats[0].func = [&](Game* game, std::vector<int> args) {
        if (!isdigit(args[0]) || !isdigit(args[1])) return;
        int epsd, map;

        if (WadManager::get()->getGameMode() == commercial) {
            epsd = 1; //jff was 0, but espd is 1-based
            map = (args[0] - '0') * 10 + args[1] - '0';
        } else {
            epsd = args[0] - '0';
            map = args[1] - '0';
        }
        m_musicManager->playSong(epsd, map);
    };

    //idclev
    m_game->m_cheatsManager.m_cheats[16].func = [&](Game* game, std::vector<int> args) {
        if (!isdigit(args[0]) || !isdigit(args[1])) return;
        int epsd, map;

        if (WadManager::get()->getGameMode() == commercial) {
            epsd = 1; //jff was 0, but espd is 1-based
            map = (args[0] - '0') * 10 + args[1] - '0';
        } else {
            epsd = args[0] - '0';
            map = args[1] - '0';
        }
        loadMap(epsd, map);
    };
}