#include "doom_layer.hpp"
#include "doom/angle.hpp"
#include "doom/defs.hpp"
#include "doom/sounds.hpp"
#include "doom/type.hpp"
#include "engine/core/app.hpp"
#include "engine/core/input.hpp"
#include "engine/core/window.hpp"
#include "engine/render/renderer.hpp"
#include "font.hpp"
#include "settings.hpp"
#include "wad_manager.hpp"

#include <ankerl/unordered_dense.h>
#include <imgui.h>
#include <imgui_internal.h>
#include <misc/cpp/imgui_stdlib.h>
#include <algorithm>
#include <string.h>
#include <variant>

using namespace doom;

void DoomLayer::onInit() {
    WadManager::get()->getPalettesTexture();
    WadManager::get()->getColormapTexture();

    m_settingsManager.loadSettings("settings.json");
    m_settingsManager.addCallback("display.fullscreen", [&]() {
        App::get()->getWindow()->setFullscreen(m_settingsManager.get<bool>("display.fullscreen"));
    });
    App::get()->getWindow()->setFullscreen(m_settingsManager.get<bool>("display.fullscreen", false));

    m_game = std::make_unique<DoomGame>(m_settingsManager);

    Font::init(m_game.get());
    setupMenuLayer();
    setupCheatOverrides();

    if (m_args.complevel)
        m_game->m_compLevel = (CompLevel)m_args.complevel.value();
    if (m_args.skill)
        m_game->m_skillInfo = m_game->m_skillInfos[m_args.skill.value()];

    if (auto opt = WadManager::get()->getWadCompLevel()) {
        m_game->m_compLevel = opt.value();
    }
    m_musicManager.emplace(std::span<MusicInfo>(m_game->m_music), m_settingsManager);

    if (!m_args.demos.empty()) {
        m_game->m_demoManager.loadDemo(m_args.demos.back());
        m_game->m_rng.clear();
        m_game->m_demoPlayback = true;
        m_game->m_skillInfo = m_game->m_skillInfos[m_game->m_demoManager.m_skill];
        m_mapSession.emplace(
            m_game->m_demoManager.m_episode, m_game->m_demoManager.m_map, &m_musicManager.value(), m_game.get());
        return;
    } else {
        m_game->m_gameState = GS_DEMOSCREEN;
        m_menuLayer->setCurrentMenu(MenuKind::MainMenu);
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

void DoomLayer::setupMenuLayer() {
    auto ml = std::make_unique<MenuLayer>(m_game.get());
    m_menuLayer = ml.get();
    m_menuLayer->setNewGameCallback([&](int episode, int skill) {
        m_game->m_skillInfo = m_game->m_skillInfos[skill];
        int map;
        if (m_game->m_episodes.empty()) {
            episode = map = 1;
        } else {
            map = m_game->m_episodes[episode].m_map->getMapNumber();
            episode = m_game->m_episodes[episode].m_map->getEpisode();
        }
        m_mapSession.emplace(episode, map, &m_musicManager.value(), m_game.get());
        m_menuLayer->toggle(false);
    });
    App::get()->addLayer(std::move(ml));
}

void DoomLayer::onDestroy() {
    m_settingsManager.saveSettings("settings.json");
}

void DoomLayer::update() {
    double dt = std::min(App::get()->getDeltaTime(), 0.25);
    m_doomAccumulator += dt;

    while (m_doomAccumulator >= DOOM_DT) {
        switch (m_game->m_gameState) {
        case GameState::GS_LEVEL:
            if (m_settings || (m_menuLayer->getState()))
                m_game->m_input.update();
            else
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
        if (!m_settings && !m_menuLayer->getState()) {
            m_mapSession->update(frac);
            App::get()->getWindow()->setCursorMode(CursorMode::Disabled);
        } else {
            App::get()->getWindow()->setCursorMode(CursorMode::Visible);
        }
    }

    auto& input = App::get()->getInput();
    if (input.isKeyPressed(Key::P)) {
        m_settings = !m_settings;
        if (m_settings)
            m_settingsManager.saveSettings("settings.json");
    }

    if (input.isKeyHeld(Key::Left_alt) && input.isKeyPressed(Key::Enter)) {
        bool fullscreen = m_settingsManager.get<bool>("display.fullscreen", false);
        m_settingsManager.set("display.fullscreen", !fullscreen);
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
        // menuGui();
    }

    if (m_settings) {
        settingsGui();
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

inline ImVec2 operator+(const ImVec2& a, const ImVec2& b) {
    return {a.x + b.x, a.y + b.y};
}
inline ImVec2 operator-(const ImVec2& a, const ImVec2& b) {
    return {a.x - b.x, a.y - b.y};
}

bool hotkey(const std::string& name, std::variant<std::monostate, Key, MouseButton>& key, const ImVec2& size_arg) {
    ImGuiWindow* window = ImGui::GetCurrentWindow();
    if (window->SkipItems)
        return false;

    ImGuiContext& g = *GImGui;
    ImGuiIO& io = g.IO;
    const ImGuiStyle& style = g.Style;

    const ImGuiID id = window->GetID(name.c_str());
    const ImVec2 label_size = ImGui::CalcTextSize(name.c_str(), nullptr, true);
    ImVec2 size = ImGui::CalcItemSize(size_arg, ImGui::CalcItemWidth(), label_size.y + style.FramePadding.y * 2.0f);

    const ImRect frame_bb(window->DC.CursorPos + ImVec2(label_size.x + style.ItemInnerSpacing.x, 0.0f),
                          window->DC.CursorPos + size);

    const ImRect total_bb(window->DC.CursorPos, frame_bb.Max);

    ImGui::ItemSize(total_bb, style.FramePadding.y);
    if (!ImGui::ItemAdd(total_bb, id, &frame_bb, ImGuiItemFlags_Inputable))
        return false;

    const bool hovered = ImGui::ItemHoverable(frame_bb, id, 0);

    if (hovered) {
        ImGui::SetHoveredID(id);
        g.MouseCursor = ImGuiMouseCursor_TextInput;
    }

    const bool focus_requested = (g.NavActivateId == id) && (g.NavActivateFlags & ImGuiActivateFlags_PreferInput);
    const bool user_clicked = hovered && io.MouseClicked[0];
    const bool first_click = user_clicked && g.ActiveId != id;

    if (focus_requested || user_clicked) {
        if (g.ActiveId != id)
            key = std::monostate();

        ImGui::SetActiveID(id, window);
        ImGui::FocusWindow(window);
    }

    bool value_changed = false;
    auto& input = App::get()->getInput();

    std::variant<std::monostate, Key, MouseButton> new_value = std::monostate();

    if (g.ActiveId == id) {
        for (int i = (int)ImGuiKey_Tab; i <= (int)ImGuiKey_KeypadEqual; i++) {
            Key ik = Input::imGuiKeyToKey((ImGuiKey)i);
            if (input.isKeyPressed(ik)) {
                new_value = ik;
                value_changed = true;
                break;
            }
        }

        if (!value_changed) {
            for (int i = (int)MouseButton::One; i <= (int)MouseButton::Last; i++) {
                if (i == (int)MouseButton::One && first_click)
                    continue;
                if (input.isMousePressed((MouseButton)i)) {
                    new_value = (MouseButton)i;
                    value_changed = true;
                    break;
                }
            }
        }

        if (value_changed) {
            key = new_value;
            ImGui::ClearActiveID();
        }

        if (input.isKeyPressed(Key::Delete)) {
            key = std::monostate();
            value_changed = true;
            ImGui::ClearActiveID();
        }

        if (g.ActiveId == id)
            ImGui::KeepAliveID(id);
    }

    if (g.ActiveId == id && io.MouseClicked[0] && !hovered) {
        io.MouseClicked[0] = false;
    }

    ImGui::RenderFrame(
        frame_bb.Min, frame_bb.Max, ImGui::GetColorU32(style.Colors[ImGuiCol_FrameBg]), true, style.FrameRounding);

    std::string buf_display = "None";

    if (std::holds_alternative<Key>(key) && g.ActiveId != id) {
        int displayKeyIndex = Input::keyToImGuiKey(std::get<Key>(key));
        if (displayKeyIndex < 0)
            displayKeyIndex = 0;
        buf_display = ImGui::GetKeyName((ImGuiKey)displayKeyIndex);
    } else if (std::holds_alternative<MouseButton>(key) && g.ActiveId != id) {
        buf_display = "Mouse" + std::to_string((int)std::get<MouseButton>(key));
    } else if (g.ActiveId == id) {
        buf_display = "<Press a key>";
    }

    const ImRect clip_rect(frame_bb.Min.x, frame_bb.Min.y, frame_bb.Min.x + size.x, frame_bb.Min.y + size.y);
    ImGui::RenderTextClipped(frame_bb.Min + style.FramePadding,
                             frame_bb.Max - style.FramePadding,
                             buf_display.c_str(),
                             NULL,
                             NULL,
                             style.ButtonTextAlign,
                             &clip_rect);

    if (label_size.x > 0)
        ImGui::RenderText(ImVec2(total_bb.Min.x, frame_bb.Min.y + style.FramePadding.y), name.c_str());

    return value_changed;
}

void DoomLayer::settingsGui() {
    ImGui::Begin("Settings");

    static int tab = 0;

    if (ImGui::BeginTabBar("settings_tabs")) {
        if (ImGui::BeginTabItem("Audio")) {
            float music = m_settingsManager.get<float>("music.volume", 8);
            if (ImGui::SliderFloat("Music Volume", &music, 0, 8)) {
                m_settingsManager.set("music.volume", music);
            }

            int sfx = m_settingsManager.get<int>("sfx.volume", 80);
            if (ImGui::SliderInt("SFX Volume", &sfx, 0, 127)) {
                m_settingsManager.set("sfx.volume", sfx);
            }

            ImGui::EndTabItem();
        }

        if (ImGui::BeginTabItem("Keybinds")) {
            auto& binds = m_settingsManager.getKeybinds();

            ImGui::BeginChild("keybind_scroll", ImVec2(0, 0), true);

            for (size_t i = 0; i < binds.size(); i++) {
                auto bind = binds[i];
                if (hotkey(SettingsManager::getKeybindName((Keybind)i), bind, {0, 0})) {
                    m_settingsManager.setKeyFor((Keybind)i, bind);
                }
            }

            ImGui::EndChild();

            ImGui::EndTabItem();
        }

        if (ImGui::BeginTabItem("Display")) {
            bool fullscreen = m_settingsManager.get<bool>("display.fullscreen", false);
            if (ImGui::Checkbox("Fullscreen", &fullscreen)) {
                m_settingsManager.set("display.fullscreen", fullscreen);
            }
            ImGui::EndTabItem();
        }

        ImGui::EndTabBar();
    }

    ImGui::End();
}

void DoomLayer::setupCheatOverrides() {
    //idmus
    m_game->m_cheatsManager.m_cheats[0].func = [&](Game* game, std::vector<int> args) {
        if (!isdigit(args[0]) || !isdigit(args[1]))
            return;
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
        if (!isdigit(args[0]) || !isdigit(args[1]))
            return;
        int epsd, map;

        if (WadManager::get()->getGameMode() == commercial) {
            epsd = 1; //jff was 0, but espd is 1-based
            map = (args[0] - '0') * 10 + args[1] - '0';
        } else {
            epsd = args[0] - '0';
            map = args[1] - '0';
        }
        m_mapSession.emplace(epsd, map, &m_musicManager.value(), game);
    };
}
