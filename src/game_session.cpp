#include "game_session.hpp"
#include "doom/defs.hpp"
#include "doom/save_deserializer.hpp"
#include "app.hpp"
#include "mesher.hpp"
#include "stretch.hpp"
#include "utils.hpp"
#include "wad_manager.hpp"

using namespace doom;

GameSession::GameSession(const Args& args) {
    m_game = std::make_unique<DoomGame>();
    m_game->m_loadMapCallback = [&]() { reloadMapInternal(); };

    Renderer* r = App::get()->getRenderer();
    auto fbi = r->getFramebuffer()->getFramebufferInfo();
    m_viewportSize = {fbi.width, fbi.height};
    m_resizeRequested = true;
    r->addResizeCallback([&](glm::vec2 size) {
        m_viewportSize = size;
        m_resizeRequested = true;
    });

    m_doomCamera.setFOV(90.f);
    m_doomCamera.resize(App::get()->getWindow()->getResolution());

    m_musicManager.emplace(std::span<MusicInfo>(m_game->m_music));
    m_statusBar.emplace(m_guiRenderer, m_game.get());
    handleArgs(args);
    setupCheatOverrides();
}

void GameSession::handleArgs(const Args& args) {
    if (args.complevel) m_game->m_compLevel = (CompLevel)args.complevel.value();
    if (args.skill) m_game->setGameSkill(args.skill.value());

    if (auto opt = WadManager::get()->getWadCompLevel()) {
        m_game->m_compLevel = opt.value();
    }
    if (args.demo) {
        m_game->m_demoManager.loadDemo(args.demo.value());
        m_game->m_demoPlayback = true;
        m_game->setGameSkill(m_game->m_demoManager.m_skill);
        loadMap(m_game->m_demoManager.m_episode, m_game->m_demoManager.m_map, true);
        return;
    } else if (args.demoRecord) {
        if (!args.skill) throw std::runtime_error("Missing --skill arg!");
        if (!args.warpEpisode) throw std::runtime_error("Missing --episode arg!");
        if (!args.warpMap) throw std::runtime_error("Missing --warp arg!");
        if (!args.complevel) throw std::runtime_error("Missing --complevel arg!");

        m_game->m_demoRecording = true;
        loadMap(args.warpEpisode.value(), args.warpEpisode.value(), true);
        m_game->m_demoManager.beginRecording();
        return;
    } else {
        m_game->m_gameState = GS_DEMOSCREEN;
        switch (WadManager::get()->getGameMode()) {
        case shareware:
        case registered:
        case retail: {
            if (args.warpEpisode && args.warpMap) {
                loadMap(args.warpEpisode.value(), args.warpMap.value(), true);
                return;
            }
            m_musicManager->playSong(MusicEnum::mus_intro);
            break;
        }
        case commercial: {
            if (args.warpMap) {
                loadMap(1, args.warpMap.value(), true);
                return;
            }
            m_musicManager->playSong(MusicEnum::mus_dm2ttl);
            break;
        }
        case indetermined:
            break;
        }
    }

    m_game->m_fastParam = args.fastMonsters;
    m_game->m_respawnParam = args.monstersRespawn;
    m_game->m_nomonsters = args.noMonsters;
}

void GameSession::loadMap(int episode, int map, bool newGame) {
    loadMap(WadManager::get()->getMap(episode, map), newGame);
}

void GameSession::loadMap(wad::Map* map, bool newGame) {
    if (!map) {
        throw std::runtime_error("Cannot find map");
    }
    if (!map->isLoaded()) WadManager::get()->loadMap(*map);
    if (newGame) m_game->m_rng.clear();
    bool same = m_map == map;
    m_map = map;
    reloadMap();
    if (!same) m_musicManager->playSong(m_map->getEpisode(), m_map->getMapNumber());
}

void GameSession::reloadMap() {
    m_game->m_addMobjCallback = nullptr;
    m_game->m_removeMobjCallback = nullptr;
    m_game->loadMap(*m_map);
}

void GameSession::loadFromSave(const std::filesystem::path& path) {
    auto saved = m_game->m_loadMapCallback;
    m_game->m_addMobjCallback = nullptr;
    m_game->m_removeMobjCallback = nullptr;
    m_game->m_loadMapCallback = nullptr;
    SaveDeserializer deserializer(m_game.get());
    deserializer.deserialize(path);
    wad::Map* prev = m_map;
    m_map = WadManager::get()->getMap(m_game->m_map.m_episode, m_game->m_map.m_mapNum);
    reloadMapInternal();
    m_game->m_loadMapCallback = saved;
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

    m_sceneRenderer =
        std::make_unique<DoomSceneRenderer>(mobjs, allMeshes, m_game.get(), m_sectorBuffer, m_sidedefBuffer);
    m_sceneRenderer->resize({m_viewportSize.x, m_viewportSize.y});

    for (auto& splitPair : walls.m_splits) {
        m_game->m_map.m_sectors[splitPair.first].m_split = splitPair.second;
    }

    m_bgTexture = WadManager::get()->getTexture(m_game->m_mapInfoManager.getBorderTexture());
    m_statusBar->start();

    m_game->m_input.update();
}

void GameSession::update() {
    if (m_resizeRequested) {
        if (m_sceneRenderer) m_sceneRenderer->resize({m_viewportSize.x, m_viewportSize.y});
        m_doomCamera.resize({m_viewportSize.x, m_viewportSize.y});
        m_resizeRequested = false;
    }

    double dt = std::min(App::get()->getDeltaTime(), 0.25);
    m_doomAccumulator += dt;

    while (m_doomAccumulator >= DOOM_DT) {
        switch (m_game->m_gameState) {
        case GS_LEVEL:
            m_statusBar->update();
            if (m_pauseReasons != 0)
                m_game->m_input.update();
            else
                m_game->tick();
            break;
        case GS_INTERMISSION:
            if (m_game->m_intermissionScreen.bcnt == 1) {
                m_musicManager->playSong(WadManager::get()->getGameMode() == commercial ? mus_dm2int : mus_inter);
            }
            if (m_pauseReasons != 0)
                m_game->m_input.update();
            else
                m_game->tick();
            break;
        default:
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
            loadMap(map, false);
        }
    } else if (input.isKeyPressed(Key::Page_up)) {
        if (wad::Map* map = m_game->m_mapInfoManager.prevMap()) {
            loadMap(map, false);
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

    if (input.isMousePressed(MouseButton::Four)) {
        m_game->m_verticalMouseMovement = !m_game->m_verticalMouseMovement;
    }

    if (input.isKeyPressed(Key::Backslash)) {
        m_game->m_freeAim = !m_game->m_freeAim;
    } else if (input.isKeyPressed(Key::Kp_add)) {
        if (m_game->m_demoPlayback) {
            m_game->m_demoManager.restartPlayback();
        }
        reloadMap();
    } else if (input.isKeyPressed(Key::Equal)) {
        int cur = Settings::get("display.blocks", 10);
        if (cur < 11) Settings::set("display.blocks", cur + 1);
    } else if (input.isKeyPressed(Key::Minus)) {
        int cur = Settings::get("display.blocks", 10);
        if (cur > 10) Settings::set("display.blocks", cur - 1);
    }
}

void GameSession::draw() {
    switch (m_game->m_gameState) {
    case GS_LEVEL: {
        auto& fbi = App::get()->getRenderer()->getFramebuffer()->getFramebufferInfo();

        if (m_bgTexture.m_texture) m_guiRenderer.fillTexture(0, 0, m_bgTexture, fbi.width, fbi.height, VPT_STRETCH);
        m_statusBar->draw();
        m_guiRenderer.draw();
        if (m_sceneRenderer) m_sceneRenderer->draw(m_doomCamera.getCamera(), m_pauseReasons != 0);
        break;
    }
    case GS_INTERMISSION: {
        m_game->m_intermissionScreen.draw(m_guiRenderer);
        m_guiRenderer.draw();
        break;
    }
    default:
        break;
    }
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
        loadMap(epsd, map, false);
    };
}