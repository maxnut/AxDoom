#include "doom_layer.hpp"
#include "app.hpp"
#include "engine/core/input.hpp"
#include "game_session.hpp"
#include "settings.hpp"
#include "utils.hpp"

#include <ankerl/unordered_dense.h>
#include <imgui.h>
#include <imgui_internal.h>
#include <misc/cpp/imgui_stdlib.h>
#include <string.h>
#include <variant>

using namespace doom;

void DoomLayer::update() {
    m_gameSession.update();

    auto& input = App::get()->getInput();
    auto& settings = App::get()->getSettings();

    if (input.isKeyPressed(Key::P)) {
        m_settings = !m_settings;
        if (!m_settings) {
            settings.saveSettings(utils::getAppDirectory(utils::AppDirectory::Config) / "settings.json");
            m_gameSession.unpause(PauseReason::ImGuiSettings);
        }
        else {
            m_gameSession.pause(PauseReason::ImGuiSettings);
        }
    }
}

void DoomLayer::draw() {
    m_gameSession.draw();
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

    if (m_settings) {
        settingsGui();
    }
    m_gameSession.gui();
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

    auto& settings = App::get()->getSettings();

    if (ImGui::BeginTabBar("settings_tabs")) {
        if (ImGui::BeginTabItem("Audio")) {
            float music = settings.get<float>("music.volume", 8);
            if (ImGui::SliderFloat("Music Volume", &music, 0, 8)) {
                settings.set("music.volume", music);
            }

            int sfx = settings.get<int>("sfx.volume", 80);
            if (ImGui::SliderInt("SFX Volume", &sfx, 0, 127)) {
                settings.set("sfx.volume", sfx);
            }

            ImGui::EndTabItem();
        }

        if (ImGui::BeginTabItem("Keybinds")) {
            auto& binds = settings.getKeybinds();

            ImGui::BeginChild("keybind_scroll", ImVec2(0, 0), true);

            for (size_t i = 0; i < binds.size(); i++) {
                auto bind = binds[i];
                if (hotkey(Settings::getKeybindName((Keybind)i), bind, {0, 0})) {
                    settings.setKeyFor((Keybind)i, bind);
                }
            }

            ImGui::EndChild();

            ImGui::EndTabItem();
        }

        if (ImGui::BeginTabItem("Display")) {
            bool fullscreen = settings.get<bool>("display.fullscreen", false);
            if (ImGui::Checkbox("Fullscreen", &fullscreen)) {
                settings.set("display.fullscreen", fullscreen);
            }
            ImGui::EndTabItem();
        }

        ImGui::EndTabBar();
    }

    ImGui::End();
}