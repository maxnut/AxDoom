#include "settings.hpp"
#include "json.hpp"
#include "json_fwd.hpp"

#include <variant>

static std::array<std::vector<std::variant<Key, MouseButton>>, (size_t)Keybind::Count> s_keybinds{
    std::vector<std::variant<Key, MouseButton>>{Key::W},
    {Key::S},
    {Key::A},
    {Key::D},
    {Key::Left},
    {Key::Right},
    {Key::Left_alt},
    {Key::Left_shift},
    {MouseButton::Left},
    {Key::Space},
    {Key::One},
    {Key::Two},
    {Key::Three},
    {Key::Four},
    {Key::Five},
    {Key::Six},
    {Key::Seven},
    {Key::Eight},
    {Key::Nine},
    {},
    {Key::Page_up},
    {Key::Page_down},
    {},
    {},
    {Key::Home},
    {Key::Equal},
    {Key::Minus},
    {Key::Tab},
    {Key::I},
    {Key::K},
    {Key::J},
    {Key::L},
    {Key::F},
    {Key::R},
    {Key::P},
    {Key::O},
    {},
    {},
    {},
    {Key::Caps_lock},
    {},
    {},
    {},
    {},
    {},
    {},
    {},
    {},
    {},
    {},
    {},
    {},
    {},
};

static nlohmann::json s_settings;

namespace {
class CallbackList : public EventBase {
public:
    uint64_t add(std::function<void()> cb) {
        uint64_t id = m_nextId++;
        m_callbacks.emplace(id, std::move(cb));
        return id;
    }

    void unsubscribe(uint64_t id) override { m_callbacks.erase(id); }

    void run() {
        for (auto& [_, cb] : m_callbacks) cb();
    }

private:
    ankerl::unordered_dense::map<uint64_t, std::function<void()>> m_callbacks;
    uint64_t m_nextId = 1;
};
}

static ankerl::unordered_dense::map<std::string, std::unique_ptr<CallbackList>> s_callbacks;
static std::array<std::string, (size_t)Keybind::Count> s_keybindNames = {
    "Move Forwards",
    "Move Backwards",
    "Move Left",
    "Move Right",
    "Turn Left",
    "Turn Right",
    "Strafe",
    "Walk",
    "Shoot",
    "Use",
    "Fist",
    "Pistol",
    "Shotgun",
    "Chaingun",
    "Rocket Launcher",
    "Plasma",
    "BFG",
    "Chainsaw",
    "Super Shotgun",
    "Turn 180",
    "Previous Map",
    "Next Map",
    "Vertical Mouse Movement",
    "Free Aim",
    "Reload Map",
    "Increase Display Blocks",
    "Decrease Display Blocks",
    "Toggle Automap",
    "Automap Forward",
    "Automap Backward",
    "Automap Left",
    "Automap Right",
    "Automap Follow",
    "Automap Rotate",
    "Automap Zoom In",
    "Automap Zoom Out",
    "Increase Gamespeed",
    "Decrease Gamespeed",
    "Reset Gamespeed",
    "Autorun",
    "Rewind",
    "God Mode",
    "Noclip",
    "Full Ammo",
    "Ammo and Keys",
    "Give Chainsaw",
    "Fly",
    "No Target",
    "Fast Monsters",
    "Smart Monsters",
    "Kill Monsters",
    "Reveal Map",
    "Fake Archvile Jump",
};

static std::array<KeybindCategory, (size_t)Keybind::Count> s_keybindCategories = {
    KeybindCategory::Movement, // MoveForwards
    KeybindCategory::Movement, // MoveBackwards
    KeybindCategory::Movement, // MoveLeft
    KeybindCategory::Movement, // MoveRight
    KeybindCategory::Movement, // TurnLeft
    KeybindCategory::Movement, // TurnRight
    KeybindCategory::Movement, // Strafe
    KeybindCategory::Movement, // Walk
    KeybindCategory::Weapons,  // Shoot
    KeybindCategory::Movement, // Use
    KeybindCategory::Weapons,  // Fist
    KeybindCategory::Weapons,  // Pistol
    KeybindCategory::Weapons,  // Shotgun
    KeybindCategory::Weapons,  // Chaingun
    KeybindCategory::Weapons,  // RocketLauncher
    KeybindCategory::Weapons,  // Plasma
    KeybindCategory::Weapons,  // BFG
    KeybindCategory::Weapons,  // Chainsaw
    KeybindCategory::Weapons,  // SSG
    KeybindCategory::Movement, // Turn180
    KeybindCategory::Game,     // PrevMap
    KeybindCategory::Game,     // NextMap
    KeybindCategory::Game,     // VertMouseMovement
    KeybindCategory::Game,     // FreeAim
    KeybindCategory::Game,     // ReloadMap
    KeybindCategory::Game,     // BlockUp
    KeybindCategory::Game,     // BlockDown
    KeybindCategory::Automap,  // Automap
    KeybindCategory::Automap,  // AutomapForward
    KeybindCategory::Automap,  // AutomapBackward
    KeybindCategory::Automap,  // AutomapLeft
    KeybindCategory::Automap,  // AutomapRight
    KeybindCategory::Automap,  // AutomapFollow
    KeybindCategory::Automap,  // AutomapRotate
    KeybindCategory::Automap,  // AutomapZoomIn
    KeybindCategory::Automap,  // AutomapZoomOut
    KeybindCategory::Game,     // GameSpeedIncrease
    KeybindCategory::Game,     // GameSpeedDecrease
    KeybindCategory::Game,     // GameSpeedReset
    KeybindCategory::Game,     // Autorun
    KeybindCategory::Game,     // Rewind
    KeybindCategory::Cheats,   // CheatGod
    KeybindCategory::Cheats,   // CheatNoClip
    KeybindCategory::Cheats,   // CheatFullAmmo
    KeybindCategory::Cheats,   // CheatFullAmmoKeys
    KeybindCategory::Cheats,   // CheatChainsaw
    KeybindCategory::Cheats,   // CheatFly
    KeybindCategory::Cheats,   // CheatNoTarget
    KeybindCategory::Cheats,   // CheatFastMonsters
    KeybindCategory::Cheats,   // CheatSmartMonsters
    KeybindCategory::Cheats,   // CheatKillAll
    KeybindCategory::Cheats,   // CheatMap
    KeybindCategory::Cheats,   // CheatAvj
};

static std::array<std::string, (size_t)KeybindCategory::Count> s_keybindCategoryNames = {
    "Movement",
    "Weapons",
    "Automap",
    "Game",
    "Cheats",
};

nlohmann::json& settings::getStorage() {
    return s_settings;
}

void settings::loadSettings(const std::filesystem::path& path) {
    std::ifstream file(path);
    if (!file.is_open()) return;

    file.seekg(0, std::ios::end);
    if (file.tellg() == 0) return;
    file.seekg(0, std::ios::beg);

    try {
        nlohmann::json input;
        file >> input;

        if (input.contains("settings")) {
            s_settings = input["settings"];
        }

        if (input.contains("keybinds") && input["keybinds"].is_object()) {
            const auto& keys = input["keybinds"];

            for (size_t i = 0; i < s_keybinds.size(); i++) {
                auto it = keys.find(s_keybindNames[i]);
                if (it == keys.end() || !it->is_array()) continue;

                const auto& bsj = *it;
                s_keybinds[i].clear();

                for (auto bj : bsj) {
                    if (!bj.contains("kind") || !bj.contains("value")) continue;

                    int kind = bj["kind"].get<int>();
                    int value = bj["value"].get<int>();

                    if (kind == 0) {
                        s_keybinds[i].push_back(static_cast<Key>(value));
                    } else if (kind == 1) {
                        s_keybinds[i].push_back(static_cast<MouseButton>(value));
                    }
                }
            }
        }
    } catch (nlohmann::json::exception e) {
        spdlog::error("Failed to load settings: {}", e.what());
    }
}

void settings::saveSettings(const std::filesystem::path& path) {
    std::filesystem::create_directories(path.parent_path());

    std::ofstream file(path);
    if (!file.is_open()) return;

    nlohmann::json output;
    output["settings"] = s_settings;
    nlohmann::json keys;
    for (size_t i = 0; i < s_keybinds.size(); i++) {
        auto& binds = s_keybinds[i];
        nlohmann::json bsj = nlohmann::json::array();
        for (auto& bind : binds) {
            nlohmann::json bj;
            bj["kind"] = bind.index();
            bj["value"] =
                std::holds_alternative<Key>(bind) ? (int)std::get<Key>(bind) : (int)std::get<MouseButton>(bind);
            bsj.push_back(bj);
        }
        keys[s_keybindNames[i]] = bsj;
    }
    output["keybinds"] = keys;
    file << output;
}

const std::vector<std::variant<Key, MouseButton>>& settings::getKeyFor(Keybind keybind) {
    return s_keybinds[(size_t)keybind];
}

void settings::setKeysFor(Keybind keybind, std::vector<std::variant<Key, MouseButton>> keys) {
    s_keybinds[(size_t)keybind] = keys;
}

const std::array<std::vector<std::variant<Key, MouseButton>>, (size_t)Keybind::Count>& settings::getKeybinds() {
    return s_keybinds;
}

Subscription settings::addCallback(const std::string& key, std::function<void()> callback) {
    auto& list = s_callbacks[key];
    if (!list) list = std::make_unique<CallbackList>();
    uint64_t id = list->add(std::move(callback));
    return Subscription(list.get(), id);
}

const std::string& settings::getKeybindName(Keybind key) {
    return s_keybindNames[(size_t)key];
}

KeybindCategory settings::getKeybindCategory(Keybind key) {
    return s_keybindCategories[(size_t)key];
}

const std::string& settings::getKeybindCategoryName(KeybindCategory category) {
    return s_keybindCategoryNames[(size_t)category];
}

void settings::runCallbacks(const std::string& key) {
    if (auto it = s_callbacks.find(key); it != s_callbacks.end()) {
        it->second->run();
    }
}