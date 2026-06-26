#include "doom_layer.hpp"
#include "doom/angle.hpp"
#include "doom/defs.hpp"
#include "doom/sounds.hpp"
#include "engine/core/app.hpp"
#include "engine/core/window.hpp"
#include "engine/render/renderer.hpp"
#include "wad_manager.hpp"

#include <ankerl/unordered_dense.h>
#include <imgui.h>
#include <algorithm>

using namespace doom;

void DoomLayer::onInit() {
    WadManager::get()->getPalettesTexture();
    WadManager::get()->getColormapTexture();

    m_musicManager.emplace(std::span<MusicInfo>(g_doomMusic, DOOM_NUMMUSIC));

    m_game = std::make_unique<DoomGame>();
    m_game->m_compLevel = (CompLevel)m_args.complevel;
    m_game->m_skillInfo = m_game->m_skillInfos[m_args.skill];

    if (!m_args.demos.empty()) {
        m_game->m_demoManager.loadDemo(m_args.demos.back());
        m_game->m_rng.clear();
        m_game->m_demoPlayback = true;
        m_game->m_skillInfo = m_game->m_skillInfos[m_game->m_demoManager.m_skill];
        m_mapSession.emplace(
            m_game->m_demoManager.m_episode, m_game->m_demoManager.m_map, &m_musicManager.value(), m_game.get());
        return;
    } else {
        switch (WadManager::get()->getGameMode()) {
        case shareware:
        case registered:
        case retail: {
            if (m_args.warpEpisode && m_args.warpMap) {
                m_mapSession.emplace(
                    m_args.warpEpisode.value(), m_args.warpMap.value(), &m_musicManager.value(), m_game.get());
                return;
            }
            m_musicManager->playSong(MusicEnum::mus_intro);
            break;
        }
        case commercial: {
            if (m_args.warpMap) {
                m_mapSession.emplace(1, m_args.warpMap.value(), &m_musicManager.value(), m_game.get());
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

void DoomLayer::update() {
    double dt = std::min(App::get()->getDeltaTime(), 0.25);
    m_doomAccumulator += dt;

    while (m_doomAccumulator >= DOOM_DT) {
        switch (m_game->m_gameState) {
        case GameState::GS_LEVEL:
            m_game->tick();
            break;
        default:
            m_game->m_input.update();
            break;
        }

        m_doomAccumulator -= DOOM_DT;
    }

    double frac = m_doomAccumulator / DOOM_DT;

    if (m_mapSession) {
        m_mapSession->update(frac);
        App::get()->getWindow()->setCursorMode(CursorMode::Disabled);
    }

    auto& input = App::get()->getInput();
    if (input.isKeyPressed(Key::Escape) && m_mapSession) {
        m_mapSession = std::nullopt;
        m_game->m_gameState = GS_DEFAULT;
        App::get()->getWindow()->setCursorMode(CursorMode::Visible);
    }

    if (input.isKeyHeld(Key::Left_alt) && input.isKeyPressed(Key::Enter)) {
        App::get()->getWindow()->setFullscreen(!App::get()->getWindow()->isFullscreen());
    }
}

void DoomLayer::draw() {
    if (m_mapSession) {
        m_mapSession->draw();
    }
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

    if (m_game->m_gameState == GS_LEVEL && m_mapSession) {
        m_mapSession->gui();
    } else if (m_game->m_gameState == GS_DEFAULT) {
        menuGui();
    }
}

void DoomLayer::menuGui() {
    ImGuiViewport* viewport = ImGui::GetMainViewport();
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

    if (WadManager::get()->getGameMode() != doom::commercial) {
        ImGui::InputInt("Episode", &m_guiEpisode);
    }
    ImGui::InputInt("Map", &m_guiMap);
    if (ImGui::Button("Play!")) {
        m_mapSession.emplace(m_guiEpisode, m_guiMap, &m_musicManager.value(), m_game.get());
    }
    ImGui::End();
}

void DoomLayer::settingsGui() {}
