#include "settings.hpp"
#include "ankerl/unordered_dense.h"
#include "json.hpp"

#include <filesystem>
#include <fstream>
#include <variant>

static std::array<std::variant<std::monostate, Key, MouseButton>, (size_t)Keybind::Count> s_keybinds{};
static nlohmann::json s_settings;
static ankerl::unordered_dense::map<std::string, std::vector<std::function<void()>>> s_callbacks;
static std::array<std::string, (size_t)Keybind::Count> s_keybindNames = {
    "Move Forwards", "Move Backwards", "Move Left",       "Move Right", "Turn Left", "Turn Right",
    "Strafe",        "Walk",           "Shoot",           "Use",        "Fist",      "Pistol",
    "Shotgun",       "Chaingun",       "Rocket Launcher", "Plasma",     "BFG",       "Chainsaw",
    "Super Shotgun", "Turn 180"};

nlohmann::json& Settings::getStorage() {
    return s_settings;
}

void Settings::loadSettings(const std::filesystem::path& path) {
    std::ifstream file(path);
    if (!file.is_open()) return;

    nlohmann::json input;
    file >> input;

    if (input.contains("settings")) {
        s_settings = input["settings"];
    }

    if (input.contains("keybinds") && input["keybinds"].is_object()) {
        const auto& keys = input["keybinds"];

        for (size_t i = 0; i < s_keybinds.size(); i++) {
            auto it = keys.find(s_keybindNames[i]);
            if (it == keys.end() || !it->is_object()) continue;

            const auto& bj = *it;

            if (!bj.contains("kind") || !bj.contains("value")) continue;

            int kind = bj["kind"].get<int>();
            int value = bj["value"].get<int>();

            if (kind == 1) {
                s_keybinds[i] = static_cast<Key>(value);
            } else if (kind == 2) {
                s_keybinds[i] = static_cast<MouseButton>(value);
            } else {
                s_keybinds[i] = std::monostate{};
            }
        }
    }
}

void Settings::saveSettings(const std::filesystem::path& path) {
    std::filesystem::create_directories(path.parent_path());

    std::ofstream file(path);
    if (!file.is_open()) return;

    nlohmann::json output;
    output["settings"] = s_settings;
    nlohmann::json keys;
    for (size_t i = 0; i < s_keybinds.size(); i++) {
        auto& bind = s_keybinds[i];
        if (std::holds_alternative<std::monostate>(bind)) continue;
        nlohmann::json bj;
        bj["kind"] = bind.index();
        bj["value"] = std::holds_alternative<Key>(bind) ? (int)std::get<Key>(bind) : (int)std::get<MouseButton>(bind);
        keys[s_keybindNames[i]] = bj;
    }
    output["keybinds"] = keys;
    file << output;
}

std::variant<std::monostate, Key, MouseButton> Settings::getKeyFor(Keybind keybind) {
    return s_keybinds[(size_t)keybind];
}

void Settings::setKeyFor(Keybind keybind, std::variant<std::monostate, Key, MouseButton> key) {
    s_keybinds[(size_t)keybind] = key;
}

const std::array<std::variant<std::monostate, Key, MouseButton>, (size_t)Keybind::Count>& Settings::getKeybinds() {
    return s_keybinds;
}

void Settings::addCallback(const std::string& key, std::function<void()> callback) {
    s_callbacks[key].push_back(callback);
}

const std::string& Settings::getKeybindName(Keybind key) {
    return s_keybindNames[(size_t)key];
}

void Settings::runCallbacks(const std::string& key) {
    if (auto it = s_callbacks.find(key); it != s_callbacks.end()) {
        for (auto& callback : it->second) {
            callback();
        }
    }
}