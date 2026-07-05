#pragma once

#include "ankerl/unordered_dense.h"
#include "engine/core/input.hpp"

#include <filesystem>
#include <functional>
#include <json_fwd.hpp>
#include <string_view>
#include <variant>

enum class Keybind {
    MoveForwards,
    MoveBackwards,
    MoveLeft,
    MoveRight,
    TurnLeft,
    TurnRight,
    Strafe,
    Walk,
    Shoot,
    Use,
    Fist,
    Pistol,
    Shotgun,
    Chaingun,
    RocketLauncher,
    Plasma,
    BFG,
    Chainsaw,
    SSG,
    Turn180,
    Count
};

class SettingsManager {
public:
    std::variant<std::monostate, Key, MouseButton> getKeyFor(Keybind keybind) const { return m_keybinds[(size_t)keybind]; }
    void setKeyFor(Keybind keybind, std::variant<std::monostate, Key, MouseButton> key) { m_keybinds[(size_t)keybind] = key; }
    const std::array<std::variant<std::monostate, Key, MouseButton>, (size_t)Keybind::Count>& getKeybinds() const { return m_keybinds; }

    template <typename T> T get(const std::string& key, const T& defaultValue) {
        if (auto it = m_settings.find(key); it != m_settings.end()) {
            return it->get<T>();
        }
        return defaultValue;
    }

    template <typename T> T get(const std::string& key) { return m_settings[key].get<T>(); }

    template <typename T> void set(const std::string& key, const T& value) {
        m_settings[key] = value;
        if (auto it = m_callbacks.find(key); it != m_callbacks.end()) {
            for (auto& callback : it->second) {
                callback();
            }
        }
    }

    void addCallback(const std::string& key, std::function<void()> callback) { m_callbacks[key].push_back(callback); }

    void loadSettings(const std::filesystem::path& path);
    void saveSettings(const std::filesystem::path& path);

    std::filesystem::path saveFilePath(std::string_view name, int idx, int page);
    void clearSaveFile(int idx, int page);
    
    static const std::string& getKeybindName(Keybind key) { return s_keybindNames[(size_t)key]; }

private:
    std::array<std::variant<std::monostate, Key, MouseButton>, (size_t)Keybind::Count> m_keybinds{};
    nlohmann::json m_settings;
    ankerl::unordered_dense::map<std::string, std::vector<std::function<void()>>> m_callbacks;

    static std::array<std::string, (size_t)Keybind::Count> s_keybindNames;
};