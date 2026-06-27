#include "settings.hpp"
#include "json_fwd.hpp"
#include <fstream>
#include <variant>

std::array<std::string, (size_t)Keybind::Count> SettingsManager::s_keybindNames = {
    "Move Forwards", "Move Backwards", "Move Left",       "Move Right", "Turn Left", "Turn Right",
    "Strafe",        "Walk",           "Shoot",           "Use",        "Fist",      "Pistol",
    "Shotgun",       "Chaingun",       "Rocket Launcher", "Plasma",     "BFG",       "Chainsaw",
    "Super Shotgun", "Turn 180"};

void SettingsManager::loadSettings(const std::filesystem::path& path) {
    std::ifstream file(path);
    if (!file.is_open())
        return;

    nlohmann::json input;
    file >> input;

    if (input.contains("settings")) {
        m_settings = input["settings"];
    }

    if (input.contains("keybinds") && input["keybinds"].is_object()) {
        const auto& keys = input["keybinds"];

        for (size_t i = 0; i < m_keybinds.size(); i++) {
            auto it = keys.find(s_keybindNames[i]);
            if (it == keys.end() || !it->is_object())
                continue;

            const auto& bj = *it;

            if (!bj.contains("kind") || !bj.contains("value"))
                continue;

            int kind = bj["kind"].get<int>();
            int value = bj["value"].get<int>();

            if (kind == 1) {
                m_keybinds[i] = static_cast<Key>(value);
            } else if (kind == 2) {
                m_keybinds[i] = static_cast<MouseButton>(value);
            } else {
                m_keybinds[i] = std::monostate{};
            }
        }
    }
}

void SettingsManager::saveSettings(const std::filesystem::path& path) {
    std::ofstream file(path);
    if (!file.is_open())
        return;
    
    nlohmann::json output;
    output["settings"] = m_settings;
    nlohmann::json keys;
    for (size_t i = 0; i < m_keybinds.size(); i++) {
        auto& bind = m_keybinds[i];
        if (std::holds_alternative<std::monostate>(bind))
            continue;
        nlohmann::json bj;
        bj["kind"] = bind.index();
        bj["value"] = std::holds_alternative<Key>(bind) ? (int)std::get<Key>(bind) : (int)std::get<MouseButton>(bind);
        keys[s_keybindNames[i]] = bj;
    }
    output["keybinds"] = keys;
    file << output;
}
