#include "args.hpp"
#include "doom_layer.hpp"
#include "app.hpp"
#include "cxxopts.hpp"
#include "game_session.hpp"
#include "stretch.hpp"
#include "text_color.hpp"
#include "utils.hpp"
#include <filesystem>
#include <functional>
#include <iostream>
#include <optional>

namespace fs = std::filesystem;

std::string toLower(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return std::tolower(c); });
    return s;
}

std::optional<fs::path> findFileCaseInsensitive(const fs::path& dir, const std::string& target) {
    std::string targetLower = toLower(target);

    for (const auto& entry : fs::directory_iterator(dir)) {
        if (!entry.is_regular_file()) continue;

        std::string filename = entry.path().filename().string();

        if (toLower(filename) == targetLower) {
            return entry.path();
        }
    }

    return std::nullopt;
}
namespace fs = std::filesystem;

static Args parseDoomArgs(int argc, char** argv) {
    cxxopts::Options options("dsda++");

    options.add_options()("iwad", "IWAD file", cxxopts::value<std::string>())(
        "skill", "Skill (1-5)", cxxopts::value<int>()->default_value("3"))

        ("warp", "Warp to map (e.g. 1 or 01)", cxxopts::value<int>())(
            "episode", "Episode warp (Doom1)", cxxopts::value<int>())(
            "record", "Demo recording file", cxxopts::value<std::string>())

            ("complevel", "Compatibility level (Boom, MBF, etc.)", cxxopts::value<int>())("h,help", "Print help");
    options.add_options("positional")("files", "file list", cxxopts::value<std::vector<std::string>>());

    options.parse_positional({"files"});
    auto result = options.parse(argc, argv);

    if (result.count("help")) {
        std::cout << options.help() << "\n";
        std::exit(0);
    }

    Args args;

    if (result.count("iwad")) args.iwad = result["iwad"].as<std::string>();

    if (result.count("files")) {
        auto list = result["files"].as<std::vector<std::string>>();
        for (auto& file : list) {
            if (file.ends_with(".wad"))
                args.pwads.push_back(file);
            else if (file.ends_with(".lmp"))
                args.demos.push_back(file);
        }
    }

    if (result.count("skill")) args.skill = result["skill"].as<int>();

    if (result.count("warp")) args.warpMap = result["warp"].as<int>();

    if (result.count("episode")) args.warpEpisode = result["episode"].as<int>();

    if (result.count("complevel")) args.complevel = result["complevel"].as<int>();

    if (result.count("record")) args.demoRecord = result["record"].as<std::string>();

    return args;
}

int main(int argc, char** argv) {
    WadManager* wm = WadManager::get();
    Args args = parseDoomArgs(argc, argv);

    if (args.iwad) {
        wm->loadIWAD(*args.iwad);
    } else {
        auto doom2 = findFileCaseInsensitive(fs::current_path(), "doom2.wad");
        if (doom2) {
            wm->loadIWAD(doom2->string());
        } else {
            throw std::runtime_error("No IWAD specified or found.");
        }
    }

    for (const auto& pwad : args.pwads) {
        wm->loadPWAD(pwad);
    }

    Settings::loadSettings(utils::getAppDirectory(utils::AppDirectory::Config) / "settings.json");

    App::setup(GraphicsAPI::Vulkan);
    App* app = App::get();
    app->setVsyncMode(VsyncMode::Disabled);
    app->getWindow()->setTitle("dsda++");

    auto cmd = app->getDeviceManager()->getCommandList();
    cmd->open();
    GameSession gameSession(args);
    Font::init(gameSession.getGame());
    TextColor::loadTextColor();
    doom::dsda_EvaluatePatchScale();
    doom::dsda_SetupStretchParams();
    App::get()->getRenderer()->addResizeCallback([](glm::vec2 size) {
        doom::dsda_EvaluatePatchScale();
        doom::dsda_SetupStretchParams();
    });
    app->addLayer(std::make_unique<DoomLayer>(gameSession));
    app->addLayer(std::make_unique<MenuLayer>(gameSession));
    cmd->commitBarriers();
    cmd->close();
    app->getDeviceManager()->getDevice()->executeCommandList(cmd);
    app->getDeviceManager()->getDevice()->runGarbageCollection();

    app->run();

    if (args.demoRecord) {
        gameSession.getGame()->m_demoManager.endRecording(args.demoRecord.value());
    }
    Settings::saveSettings(utils::getAppDirectory(utils::AppDirectory::Config) / "settings.json");

    return 0;
}