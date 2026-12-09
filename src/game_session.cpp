#include "game_session.hpp"
#include "doom/defs.hpp"
#include "doom/game.hpp"
#include "doom/save_deserializer.hpp"
#include "app.hpp"
#include "events.hpp"
#include "font.hpp"
#include "mesher.hpp"
#include "settings.hpp"
#include "utils.hpp"
#include "wad_manager.hpp"

using namespace doom;

GameSession::GameSession(const Args& args) {
    m_inputHandle = App::get()->getWindow()->attachInput(m_input);
    m_input.disableMouse();
    m_game = std::make_unique<DoomGame>(m_input);
    m_loadMapSubscription = events::mapLoaded.subscribe([&]() { reloadMapInternal(); });

    m_viewportSize =
        glm::ivec2(settings::get("display.resolution.width", 320), settings::get("display.resolution.height", 200));
    m_doomCamera.resize(m_viewportSize);
    m_resizeRequested = true;

    m_subscriptions.push_back(settings::addCallback("display.resolution.width", [this]() {
        m_viewportSize.x = settings::get("display.resolution.width", 320);
        m_resizeRequested = true;
    }));
    m_subscriptions.push_back(settings::addCallback("display.resolution.height", [this]() {
        m_viewportSize.y = settings::get("display.resolution.height", 200);
        m_resizeRequested = true;
    }));
    m_subscriptions.push_back(
        settings::addCallback("camera.fov", [this]() { m_doomCamera.setFOV(settings::get("camera.fov", 90.f)); }));

    m_subscriptions.push_back(events::preLoad.subscribe([&]() {
        m_loadMapSubscription.unsubscribe();
        m_sceneRenderer = nullptr;
    }));
    m_subscriptions.push_back(events::postLoad.subscribe([&]() {
        reloadMapInternal();
        m_loadMapSubscription = events::mapLoaded.subscribe([&]() { reloadMapInternal(); });
    }));
    m_subscriptions.push_back(events::rewindTick.subscribe([&]() {
        if (m_automap) m_automap->startDiscovery();
    }));

    m_doomCamera.setFOV(settings::get("camera.fov", 90.f));

    m_statusBar.emplace(m_guiRenderer, m_game.get());
    m_automap.emplace(m_guiRenderer, m_game.get());
    m_extendedHud.emplace(m_guiRenderer, m_game.get());
    handleArgs(args);
}

static std::pair<int, int> resolveStartMap(const Args& args, bool episodicFormat) {
    if (!args.warp.empty()) {
        if (episodicFormat) {
            int episode = args.warp[0];
            int map = args.warp.size() > 1 ? args.warp[1] : 1;

            return {episode, map};
        }

        return {1, args.warp[0]};
    }

    if (episodicFormat && args.episode) {
        return {args.episode.value(), 1};
    }

    return {1, 1};
}

void GameSession::handleArgs(const Args& args) {
    m_game->m_fastParam = args.fastMonsters;
    m_game->m_respawnParam = args.monstersRespawn;
    m_game->m_nomonsters = args.noMonsters;

    bool episodic = false;

    {
        auto* map = WadManager::get()->getMaps().front();
        episodic = !map->getId().empty() && map->getId()[0] == 'E' && map->getId()[2] == 'M';
    }

    if (args.complevel)
        m_game->m_compLevel = (CompLevel)args.complevel.value();
    else if (auto opt = WadManager::get()->getWadCompLevel()) {
        m_game->m_compLevel = opt.value();
    }
    if (args.skill) m_game->setGameSkill(args.skill.value() - 1);

    if (args.demo) {
        m_game->m_demoManager.loadDemo(args.demo.value());
        m_game->m_demoPlayback = true;
        m_game->setGameSkill(m_game->m_demoManager.m_skill);
        m_game->loadMap(m_game->m_demoManager.m_episode, m_game->m_demoManager.m_map, true, true);
        return;
    } else if (args.demoRecord) {
        if (!args.skill) utils::abort("Missing -skill arg!");
        if (!args.complevel) utils::abort("Missing -complevel arg!");

        auto pair = resolveStartMap(args, episodic);
        m_startEpisode = pair.first;
        m_startMap = pair.second;

        m_game->m_demoRecording = true;
        m_game->loadMap(m_startEpisode, m_startMap, true, true);
        m_game->m_demoManager.beginRecording();

        return;
    } else {
        m_game->m_gameState = GS_DEMOSCREEN;
        auto pair = resolveStartMap(args, episodic);

        switch (WadManager::get()->getGameMode()) {
        case shareware:
        case registered:
        case retail: {
            if (!args.warp.empty() || args.episode) {
                m_game->loadMap(pair.first, pair.second, true, true);
                break;
            }
            m_game->playSong(MusicEnum::mus_intro);
            break;
        }
        case commercial: {
            if (!args.warp.empty() || args.episode) {
                m_game->loadMap(pair.first, pair.second, true, true);
                break;
            }
            m_game->playSong(MusicEnum::mus_dm2ttl);
            break;
        }
        case indetermined:
            break;
        }
    }
}

void GameSession::reloadMapInternal() {
    m_input.disableMouse();

    float save1 = m_automap->getZoom();
    glm::vec2 save2 = m_automap->getOffset();
    m_automap = std::nullopt;

    auto deviceManager = App::get()->getDeviceManager();
    m_sectorData.clear();
    m_sectorData.reserve(m_game->m_map.m_sectors.size());
    for (auto& sector : m_game->m_map.m_sectors) {
        auto& heightsec = sector.heightsec == -1 ? sector : m_game->m_map.m_sectors[sector.heightsec];

        uint32_t floorpic = sector.floorpic.m_textureTableIndex;
        uint32_t ceilingpic = sector.ceilingpic.m_textureTableIndex;
        if (utils::isSky(sector.floorpic.m_name)) {
            floorpic = utils::tryGetFloorSkyLine(*m_game, &sector, sector.floorpic.m_name).m_textureTableIndex;
        }
        if (utils::isSky(sector.ceilingpic.m_name)) {
            ceilingpic = utils::tryGetCeilingSkyLine(*m_game, &sector, sector.ceilingpic.m_name).m_textureTableIndex;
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
    m_sectorBuffer = utils::getStructuredBuffer<SectorData>(deviceManager, m_sectorData.size(), m_sectorData.data());

    Mesher mesher(*m_game);
    OptimizedWalls walls = mesher.generateWalls();
    std::vector<GroundResult> ground = mesher.generateGround();

    m_sidedefData.clear();
    m_sidedefData.resize(m_game->m_map.m_sidedefs.size());
    for (size_t i = 0; i < m_game->m_map.m_sidedefs.size(); i++) {
        auto& side = m_game->m_map.m_sidedefs[i];
        m_sidedefData[i] = {side.toptexture.m_textureTableIndex,
                            side.midtexture.m_textureTableIndex,
                            side.bottomtexture.m_textureTableIndex,
                            side.textureoffset.toFloat(),
                            side.rowoffset.toFloat()};
        side.m_gpuData = &m_sidedefData[i];
    }

    m_sidedefBuffer =
        utils::getStructuredBuffer<SidedefData>(deviceManager, m_sidedefData.size(), m_sidedefData.data());

    std::vector<Mobj*> mobjs;
    for (auto& thinker : m_game->m_playManager.m_thinkers[th_all]) {
        if (Mobj* mobj = dyn_cast<Mobj>(thinker.get())) {
            if (mobj->isInvisible()) continue;
            mobjs.push_back(mobj);
        }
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

    m_bgTexture = WadManager::get()->getFlatTexture(m_game->m_mapInfoManager.getBorderTexture());
    m_statusBar->start();

    m_automap.emplace(m_guiRenderer, m_game.get(), save1, save2);

    m_doomAccumulator = DOOM_DT;
    m_skipNextFrameAccum = true;
    m_wipeRequested = settings::get("display.wipe_screen", true) && !m_game->m_rewindManager.isRewinding();
    m_gameStateLate = GS_DEFAULT;
}

void GameSession::update(const FrameContext& ctx) {
    m_input.enableMouse();

    if (m_resizeRequested) {
        auto r = App::get()->getRenderer();
        if (m_sceneRenderer) m_sceneRenderer->resize({m_viewportSize.x, m_viewportSize.y});
        if (m_statusBar) m_statusBar->setScaledWidth();
        m_doomCamera.resize({m_viewportSize.x, m_viewportSize.y});
        m_resizeRequested = false;
    }

    if (m_skipNextFrameAccum) {
        m_skipNextFrameAccum = false;
    } else {
        m_doomAccumulator += ctx.dt;
    }

    size_t frames = 0, limit = settings::get("game.max_tics", 4);
    while (m_doomAccumulator >= getDoomDT() && (limit == 0 || frames++ < limit)) {
        switch (m_game->m_gameState) {
        case GS_LEVEL:
            m_game->tick(m_pauseReasons != 0);
            m_statusBar->update();
            updateAnimations();
            break;
        case GS_INTERMISSION:
        case GS_FINALE:
            m_game->tick(m_pauseReasons != 0);
            break;
        default:
            m_game->tick(true);
            break;
        }

        m_input.getEvents().clear();
        m_doomAccumulator -= getDoomDT();
    }

    m_gameStateLate = m_game->m_gameState;

    double frac = m_doomAccumulator / getDoomDT();

    if (utils::isKeybindPressed(Keybind::Pause, ctx.input)) {
        bool paused = !(m_pauseReasons & static_cast<uint8_t>(PauseReason::Pause));

        if (paused) {
            pause(PauseReason::Pause);
            App::get()->getMusicManager().pauseSong();
        } else {
            unpause(PauseReason::Pause);
            App::get()->getMusicManager().resumeSong();
        }
    }

    if (m_pauseReasons == 0 && m_game->m_gameState == GS_LEVEL) {
        App::get()->getWindow()->setCursorMode(CursorMode::Disabled);
    } else {
        App::get()->getWindow()->setCursorMode(CursorMode::Visible);
        return;
    }

    m_game->interpolateView(&m_game->m_players[m_game->m_displayPlayer], m_game->getTimeFrac(frac));
    updateWallHeigts();
    updateSectorData();

    if (m_game->m_dirtySidedefRange != NO_DIRTY_SIDEDEFS) {
        size_t updateSize = m_game->m_dirtySidedefRange.y - m_game->m_dirtySidedefRange.x + 1;
        m_sidedefBuffer.write(App::get()->getDeviceManager()->getCommandList(),
                              m_sidedefData.data() + m_game->m_dirtySidedefRange.x,
                              updateSize * sizeof(SidedefData),
                              m_game->m_dirtySidedefRange.x * sizeof(SidedefData));
    }

    m_game->m_dirtyHeightSectors.clear();
    m_game->m_dirtyOtherSectors.clear();
    m_game->m_dirtySidedefRange = NO_DIRTY_SIDEDEFS;

    auto& tr = m_doomCamera.getTransform();
    tr.setPosition({m_game->m_viewX.toFloat(), m_game->m_viewZ.toFloat(), m_game->m_viewY.toFloat()});

    float yAng = 90.f - m_game->m_viewAngle.toFixed().toFloat();
    float xAng = m_game->m_viewPitch.toFixed().toFloat();

    tr.setEulerAngles({xAng, yAng, 0});

    m_doomCamera.update();
    if (m_game->m_gameState == GS_LEVEL) m_automap->update(ctx);

    if (utils::isKeybindPressed(Keybind::VertMouseMovement, ctx.input)) {
        bool enabled = !settings::get("game.vert_mouse_movement", false);
        settings::set("game.vert_mouse_movement", enabled);
        m_game->m_messageManager.addMessage(std::format("Vertical mouse movement {}", enabled ? "on" : "off"));
    } else if (utils::isKeybindPressed(Keybind::FreeAim, ctx.input)) {
        bool enabled = !settings::get("game.freeaim", false);
        settings::set("game.freeaim", enabled);
        m_game->m_messageManager.addMessage(std::format("Freelook {}", enabled ? "on" : "off"));
    } else if (utils::isKeybindPressed(Keybind::ReloadMap, ctx.input)) {
        if (m_game->m_demoPlayback) {
            m_game->m_demoManager.restartPlayback();
            m_game->loadMap(m_game->m_demoManager.m_episode, m_game->m_demoManager.m_map, true, true);
        } else if (m_game->m_demoRecording) {
            m_game->loadMap(m_startEpisode, m_startMap, true, true);
            m_game->m_demoManager.beginRecording();
        } else {
            m_game->loadMap(m_game->m_map.m_episode, m_game->m_map.m_mapNum, false, true);
        }
    } else if (utils::isKeybindPressed(Keybind::BlockUp, ctx.input) && !m_game->m_automapActive) {
        int cur = settings::get("display.blocks", 10);
        if (cur < 11) settings::set("display.blocks", cur + 1);
    } else if (utils::isKeybindPressed(Keybind::BlockDown, ctx.input) && !m_game->m_automapActive) {
        int cur = settings::get("display.blocks", 10);
        if (cur > 10) settings::set("display.blocks", cur - 1);
    } else if (utils::isKeybindPressed(Keybind::NextMap, ctx.input) && !m_game->m_demoRecording &&
               !m_game->m_demoPlayback) {
        if (wad::Map* map = m_game->m_mapInfoManager.nextMap()) {
            m_game->loadMap(*map, false, true);
        }
    } else if (utils::isKeybindPressed(Keybind::PrevMap, ctx.input) && !m_game->m_demoRecording &&
               !m_game->m_demoPlayback) {
        if (wad::Map* map = m_game->m_mapInfoManager.prevMap()) {
            m_game->loadMap(*map, false, true);
        }
    } else if (utils::isKeybindPressed(Keybind::Automap, ctx.input)) {
        m_game->m_automapActive = !m_game->m_automapActive;
        App::get()->getRenderer()->changeViewHeight(
            m_game->m_automapActive ? false : settings::get<int>("display.blocks", 10) == 11);
    } else if (utils::isKeybindPressed(Keybind::GameSpeedDecrease, ctx.input)) {
        m_speedLevel = std::max(m_speedLevel - 1, -10);
        m_game->m_messageManager.addMessage(std::format("Speed increase {}", m_speedLevel));
    } else if (utils::isKeybindPressed(Keybind::GameSpeedIncrease, ctx.input)) {
        m_speedLevel = std::min(m_speedLevel + 1, 10);
        m_game->m_messageManager.addMessage(std::format("Speed increase {}", m_speedLevel));
    } else if (utils::isKeybindPressed(Keybind::GameSpeedReset, ctx.input)) {
        m_speedLevel = 0;
        m_game->m_messageManager.addMessage(std::format("Speed increase {}", m_speedLevel));
    } else if (utils::isKeybindPressed(Keybind::Autorun, ctx.input)) {
        bool enabled = !settings::get("game.autorun", true);
        settings::set("game.autorun", enabled);
        m_game->m_messageManager.addMessage(std::format("Autorun {}", enabled ? "on" : "off"));
    } else if (utils::isKeybindPressed(Keybind::Rewind, ctx.input)) {
        m_game->m_rewindManager.rewind(settings::get("rewind.tics", 35));
        m_doomAccumulator = DOOM_DT;
        m_skipNextFrameAccum = true;
    } else if (utils::isKeybindPressed(Keybind::CheatGod, ctx.input)) {
        m_game->m_cheatsManager.activateCheat("iddqd");
    } else if (utils::isKeybindPressed(Keybind::CheatNoClip, ctx.input)) {
        m_game->m_cheatsManager.activateCheat("idclip");
    } else if (utils::isKeybindPressed(Keybind::CheatFullAmmo, ctx.input)) {
        m_game->m_cheatsManager.activateCheat("idfa");
    } else if (utils::isKeybindPressed(Keybind::CheatFullAmmoKeys, ctx.input)) {
        m_game->m_cheatsManager.activateCheat("idkfa");
    } else if (utils::isKeybindPressed(Keybind::CheatChainsaw, ctx.input)) {
        m_game->m_cheatsManager.activateCheat("idchoppers");
    } else if (utils::isKeybindPressed(Keybind::CheatFly, ctx.input)) {
        m_game->m_cheatsManager.activateCheat("fly");
    } else if (utils::isKeybindPressed(Keybind::CheatNoTarget, ctx.input)) {
        m_game->m_cheatsManager.activateCheat("notarget");
    } else if (utils::isKeybindPressed(Keybind::CheatFastMonsters, ctx.input)) {
        m_game->m_cheatsManager.activateCheat("tntfast");
    } else if (utils::isKeybindPressed(Keybind::CheatSmartMonsters, ctx.input)) {
        m_game->m_cheatsManager.activateCheat("tntsmart");
    } else if (utils::isKeybindPressed(Keybind::CheatKillAll, ctx.input)) {
        m_game->m_cheatsManager.activateCheat("tntem");
    } else if (utils::isKeybindPressed(Keybind::CheatMap, ctx.input)) {
        m_game->m_cheatsManager.activateCheat("iddt");
    }
}

void GameSession::draw(const FrameContext& ctx) {
    switch (m_gameStateLate) {
    case GS_LEVEL: {
        if (m_wipeRequested) {
            m_input.disableMouse();
            App::get()->getRenderer()->startWipe();
            m_wipeRequested = false;
        }

        auto& fbi = App::get()->getRenderer()->getFramebuffer()->getFramebufferInfo();

        if (m_bgTexture.m_texture) m_guiRenderer.fillTexture(0, 0, m_bgTexture, fbi.width, fbi.height, VPT_STRETCH);
        m_statusBar->draw();
        m_guiRenderer.draw();

        if (!m_game->m_automapActive && m_sceneRenderer)
            m_sceneRenderer->draw(m_doomCamera.getCamera(), m_pauseReasons != 0);
        else if (m_automap && m_game->m_automapActive)
            m_automap->draw(ctx);

        drawMessage();
        drawPause();
        m_extendedHud->draw(ctx);
        m_guiRenderer.draw();

        break;
    }
    case GS_INTERMISSION: {
        m_game->m_intermissionScreen.draw(m_guiRenderer);
        drawMessage();
        drawPause();
        m_guiRenderer.draw();
        break;
    }
    case GS_FINALE: {
        m_game->m_finaleScreen.draw(m_guiRenderer);
        drawMessage();
        drawPause();
        m_guiRenderer.draw();
        break;
    }
    default:
        drawMessage();
        drawPause();
        m_guiRenderer.draw();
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

        uint32_t floorpic = sector->floorpic.m_textureTableIndex;
        uint32_t ceilingpic = sector->ceilingpic.m_textureTableIndex;
        if (utils::isSky(sector->floorpic.m_name)) {
            floorpic = utils::tryGetFloorSkyLine(*m_game, sector, sector->floorpic.m_name).m_textureTableIndex;
        }
        if (utils::isSky(sector->ceilingpic.m_name)) {
            ceilingpic = utils::tryGetCeilingSkyLine(*m_game, sector, sector->ceilingpic.m_name).m_textureTableIndex;
        }

        data.m_floorPic = floorpic;
        data.m_ceilingPic = ceilingpic;
    }

    if (!m_game->m_dirtyHeightSectors.empty() || !m_game->m_dirtyOtherSectors.empty()) {
        m_sectorBuffer.write(App::get()->getDeviceManager()->getCommandList(),
                             m_sectorData.data(),
                             m_sectorData.size() * sizeof(SectorData));
    }
}

void GameSession::updateAnimations() {
    for (auto& anim : WadManager::get()->getAnimationList()) {
        for (size_t i = 0; i < anim.m_frames.size(); i++) {
            int pic = ((m_game->m_playManager.m_levelTime / anim.m_speed + i) % anim.m_frames.size());
            if (pic == anim.m_previousFrames[i]) continue;
            anim.m_previousFrames[i] = pic;
            const LumpTexture& tex = anim.m_frames[i];
            const LumpTexture& newTex = anim.m_frames[pic];
            nvrhi::BindingSetItem item =
                nvrhi::BindingSetItem::Texture_SRV(tex.m_textureTableIndex, newTex.m_texture->getHandle());
            App::get()->getDeviceManager()->getDevice()->writeDescriptorTable(WadManager::get()->getTextureTable(),
                                                                              item);
        }
    }
}

void GameSession::drawMessage() {
    const doom::Message* message = m_game->m_messageManager.getCurrentMessage();
    if (!message) return;

    auto& font = Font::getHudFont();

    constexpr int HU_COLOR = 0x30;

    int x = 0, y = 0;

    // draw the new stuff
    int len = message->m_msg.length();

    for (size_t i = 0; i < len; i++) {
        char c = toupper(message->m_msg[i]); //jff insure were not getting a cheap toupper conv.

        if (c == '\n') // killough 1/18/98 -- support multiple lines
        {
            x = 0;
            y += font.m_lineHeight;
        } else if (c == '\t') // killough 1/23/98 -- support tab stops
            x = x - x % 80 + 80;
        else if (c == '\x1b') //jff 2/17/98 escape code for color change
        { //jff 3/26/98 changed to actual escape char
            if (++i < len) {
                char newc = message->m_msg[i];
                if (!(newc >= HU_COLOR && newc < HU_COLOR + 15) && newc < HU_COLOR) x += newc;
            }
        } else if (c != ' ' && c >= font.m_start && c <= 127) {
            int w = font.m_textures[c - font.m_start].m_patch->m_width;
            if (x + w - font.m_textures[c - font.m_start].m_patch->m_leftOffset > 320) break;
            // killough 1/18/98 -- support multiple lines:
            // CPhipps - patch drawing updated
            m_guiRenderer.drawTexture(
                x, y, font.m_textures[c - font.m_start], false, PatchTranslation(VPT_TRANS | VPT_ALIGN_LEFT_TOP));
            x += w;
        } else {
            x += font.m_spaceWidth;
            if (x >= 320) break;
        }
    }
}

void GameSession::drawPause() {
    if (!(m_pauseReasons & static_cast<uint8_t>(PauseReason::Pause))) return;
    auto pause = WadManager::get()->getPatchTexture("M_PAUSE");
    m_guiRenderer.drawTexture((320 - pause.m_patch->m_width) / 2.f, 4, pause, false, VPT_STRETCH);
}