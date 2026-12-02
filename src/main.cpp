#include "args.hpp"
#include "doom/demo/demo_manager.hpp"
#include "doom_layer.hpp"
#include "engine/core/input.hpp"
#include "menu_layer.hpp"
#include "app.hpp"
#include "cxxopts.hpp"
#include "game_session.hpp"
#include "raudio/raudio.h"
#include "utils.hpp"
#include "wad_manager.hpp"
#include "font.hpp"

namespace fs = std::filesystem;

static std::string toLower(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return std::tolower(c); });
    return s;
}

static std::optional<fs::path> findFileCaseInsensitive(const fs::path& dir, const std::string& target) {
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

static std::vector<std::string> parseCmdLine(std::string_view cmdline) {
    auto isSpace = [](char c) { return c == ' ' || (c >= '\t' && c <= '\r'); };

    std::vector<std::string> args;

    const char* p = cmdline.data();
    const char* end = p + cmdline.size();

    bool inQuote = false;

    while (true) {
        while (p < end && isSpace(*p)) ++p;

        if (p >= end || *p == '\0') break;

        std::string arg;

        while (true) {
            bool copyChar = true;

            unsigned numSlash = 0;
            while (p < end && *p == '\\') {
                ++p;
                ++numSlash;
            }

            if (p < end && *p == '"') {
                if ((numSlash & 1) == 0) {
                    if (inQuote) {
                        if (p + 1 < end && p[1] == '"') {
                            ++p;
                        } else {
                            copyChar = false;
                        }
                    } else {
                        copyChar = false;
                    }

                    inQuote = !inQuote;
                }

                numSlash >>= 1;
            }

            arg.append(numSlash, '\\');

            if (p >= end || *p == '\0' || (!inQuote && isSpace(*p))) break;

            if (copyChar) arg.push_back(*p);

            ++p;
        }

        args.emplace_back(std::move(arg));
    }

    return args;
}

static Args parseDoomArgs(int argc, char** argv) {
    cxxopts::Options options("AxDoom");

    options.add_options()("iwad", "IWAD file", cxxopts::value<std::string>())(
        "skill", "Skill level (e.g. 1-5)", cxxopts::value<int>())

        ("warp", "Warp to episode/map (e.g. -warp 1 or -warp 1 -warp 2)", cxxopts::value<std::vector<int>>())(
            "episode", "Warp to episode's first map", cxxopts::value<int>())(
            "record", "Demo recording file", cxxopts::value<std::string>())

            ("complevel", "Compatibility level (9, 21...)", cxxopts::value<int>())("respawn", "Monster respawning")(
                "fast", "Fast monsters")("nomonsters", "Don't spawn monsters")("h,help", "Print help");
    options.add_options("positional")("files", "file list", cxxopts::value<std::vector<std::string>>());
    options.add_options()("file", "File list", cxxopts::value<std::vector<std::string>>());

    options.parse_positional({"files"});

    cxxopts::ParseResult result;
    try {
        result = options.parse(argc, argv);
    } catch (cxxopts::exceptions::exception e) {
        utils::abort(e.what());
    }

    if (result.count("help")) {
        std::cout << options.help() << "\n";
        std::exit(0);
    }

    Args args;

    if (result.count("iwad")) args.iwad = utils::expandLongPath(result["iwad"].as<std::string>());

    std::vector<std::string> allFiles;

    if (result.count("files")) {
        auto list = result["files"].as<std::vector<std::string>>();
        allFiles.insert(allFiles.begin(), list.begin(), list.end());
    }
    if (result.count("file")) {
        auto list = result["file"].as<std::vector<std::string>>();
        allFiles.insert(allFiles.begin(), list.begin(), list.end());
    }

    for (auto& rawFile : allFiles) {
        std::string file = utils::expandLongPath(rawFile);
        std::string lower = toLower(file);
        if (lower.ends_with(".wad"))
            args.pwads.push_back(file);
        else if (lower.ends_with(".lmp")) {
            if (args.demo) utils::abort("Cannot play more than 1 demo!");
            args.demo = file;
        }
    }

    if (result.count("skill")) args.skill = result["skill"].as<int>();

    if (result.count("warp")) args.warp = result["warp"].as<std::vector<int>>();

    if (result.count("episode")) args.episode = result["episode"].as<int>();

    if (result.count("complevel")) args.complevel = result["complevel"].as<int>();

    if (result.count("record")) args.demoRecord = utils::expandLongPath(result["record"].as<std::string>());

    if (result.count("fast")) args.fastMonsters = true;

    if (result.count("respawn")) args.monstersRespawn = true;

    if (result.count("nomonsters")) args.noMonsters = true;

    if (args.demo) {
        auto footer = doom::DemoManager::getExDemoFooter(args.demo.value(), doom::GameType::Doom);
        if (!footer.empty()) {
            auto header = doom::DemoManager::readPWADTable(footer);
            if (!header) utils::abort("Demo footer is corrupted!");

            const doom::FileLump* params = header->lumpForName("CMDLINE");
            if (params) {
                const char* buffer = (const char*)header;
                std::string_view str = {buffer + params->filepos, (size_t)params->size};
                auto cmd = parseCmdLine(str);
                for (size_t i = 0; i < cmd.size(); i++) {
                    if (cmd[i] == "-iwad" && !args.iwad) {
                        args.iwad = utils::expandLongPath(cmd[++i]);
                    } else if (cmd[i] == "-file") {
                        args.pwads.push_back(utils::expandLongPath(cmd[++i]));
                    } else if (cmd[i] == "-complevel" && !args.complevel) {
                        args.complevel = std::stoi(cmd[++i]);
                    }
                }
            }
        }
    }

    return args;
}

static const std::vector<std::string> s_searchIwads{
    "doom2f.wad",    "doom2.wad",     "plutonia.wad", "tnt.wad",     "doom.wad",   "doom1.wad",   "doomu.wad",
    "freedoom2.wad", "freedoom1.wad", "freedm.wad",   "chex.wad",    "chex3v.wad", "chex3d2.wad", "hacx.wad",
    "rekkrsa.wad",   "bfgdoom2.wad",  "bfgdoom.wad",  "heretic.wad", "hexen.wad",  "heretic1.wad"};

static const std::vector<std::string> s_searchIwadsEpisode{
    "doom.wad", "doom1.wad", "doomu.wad", "freedoom1.wad", "chex.wad", "rekkrsa.wad", "heretic.wad", "heretic1.wad"};

int main(int argc, char** argv) {
    std::unique_ptr<WadManager> wm = std::make_unique<WadManager>();
    Args args = parseDoomArgs(argc, argv);

    settings::loadSettings(utils::getAppDirectory(utils::AppDirectory::Config) / "settings.json");

    for (const auto& pwad : args.pwads) {
        wm->loadPWAD(pwad);
    }

    bool episodicFormat = false;
    for (size_t i = 0; i < wm->getMaps().size(); i++) {
        auto* map = wm->getMaps()[i];
        if (i == 0) {
            episodicFormat = !map->getId().empty() && map->getId()[0] == 'E' && map->getId()[2] == 'M';
            continue;
        }
        bool format = !map->getId().empty() && map->getId()[0] == 'E' && map->getId()[2] == 'M';
        if (format != episodicFormat) utils::abort("Cannot combine episodic and non-episodic PWADS!");
    }

    if (args.iwad) {
        if (!std::filesystem::exists(args.iwad.value())) {
            utils::abort("Cannot find specified IWAD: " + args.iwad.value());
        }
        wm->loadIWAD(args.iwad.value());
    } else {
        const std::vector<std::string>& target = episodicFormat ? s_searchIwadsEpisode : s_searchIwads;
        std::optional<fs::path> path;
        for (auto& str : target) {
            path = findFileCaseInsensitive(fs::current_path(), str);
            if (path) break;
        }
        if (!path) {
            utils::abort("No IWAD specified or found.");
        }
        wm->loadIWAD(path->string());
    }

    spdlog::set_pattern("[%^%l%$] %v");
    spdlog::set_level(spdlog::level::trace);
#ifdef __linux__
    glfwInitHint(GLFW_PLATFORM, GLFW_PLATFORM_X11);
#endif

    {
        glfwInit();
        InitAudioDevice();
        if (!IsAudioDeviceReady()) utils::abort("Failed to init audio device");

        std::unique_ptr<App> app = App::create(GraphicsAPI::Vulkan);
        app->getWindow()->setTitle("AxDoom");

        nvrhi::ICommandList* cmd = app->getDeviceManager()->getCommandList();
        cmd->open();
        GameSession gameSession(args);
        Font::init(gameSession.getGame());
        app->addLayer(std::make_unique<DoomLayer>(gameSession));
        app->addLayer(std::make_unique<MenuLayer>(gameSession));
        cmd->commitBarriers();
        cmd->close();
        app->getDeviceManager()->getDevice()->executeCommandList(cmd);
        app->getDeviceManager()->getDevice()->runGarbageCollection();

        app->run();
        app->getDeviceManager()->getDevice()->waitForIdle();

        Font::destroy();
        CloseAudioDevice();
        glfwTerminate();

        if (args.demoRecord) {
            gameSession.getGame()->m_demoManager.endRecording(args.demoRecord.value());
        }

        wm = nullptr;
    }

    settings::saveSettings(utils::getAppDirectory(utils::AppDirectory::Config) / "settings.json");

    return 0;
}