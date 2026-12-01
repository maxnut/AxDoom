#pragma once

#include "engine/core/input.hpp"
#include "events.hpp"

#include <json_fwd.hpp>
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
    PrevMap,
    NextMap,
    VertMouseMovement,
    FreeAim,
    ReloadMap,
    BlockUp,
    BlockDown,
    Automap,
    AutomapForward,
    AutomapBackward,
    AutomapLeft,
    AutomapRight,
    AutomapFollow,
    AutomapRotate,
    AutomapZoomIn,
    AutomapZoomOut,
    GameSpeedIncrease,
    GameSpeedDecrease,
    GameSpeedReset,
    Autorun,
    Rewind,
    CheatGod,
    CheatNoClip,
    CheatFullAmmo,
    CheatFullAmmoKeys,
    CheatChainsaw,
    CheatFly,
    CheatNoTarget,
    CheatFastMonsters,
    CheatSmartMonsters,
    CheatKillAll,
    CheatMap,
    CheatAvj,
    Pause,
    Count
};

enum class KeybindCategory {
    Movement,
    Weapons,
    Automap,
    Game,
    Cheats,
    Count
};

namespace settings {
nlohmann::json& getStorage();

const std::vector<std::variant<Key, MouseButton>>& getKeyFor(Keybind keybind);
void setKeysFor(Keybind keybind, std::vector<std::variant<Key, MouseButton>> key);
const std::array<std::vector<std::variant<Key, MouseButton>>, (size_t)Keybind::Count>& getKeybinds();

void runCallbacks(const std::string& key);

template <typename T> T get(const std::string& key, const T& defaultValue) {
    if (auto it = getStorage().find(key); it != getStorage().end()) {
        return it->get<T>();
    }
    return defaultValue;
}

template <typename T> T get(const std::string& key) {
    return getStorage()[key].get<T>();
}

template <typename T> void set(const std::string& key, const T& value) {
    getStorage()[key] = value;
    runCallbacks(key);
}

[[nodiscard]] Subscription addCallback(const std::string& key, std::function<void()> callback);

void loadSettings(const std::filesystem::path& path);
void saveSettings(const std::filesystem::path& path);

const std::string& getKeybindName(Keybind key);

KeybindCategory getKeybindCategory(Keybind key);
const std::string& getKeybindCategoryName(KeybindCategory category);
}