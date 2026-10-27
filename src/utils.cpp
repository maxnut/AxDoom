#include "utils.hpp"
#include "color_range.hpp"
#include "doom/map.hpp"
#include "doom/specials.hpp"
#include "app.hpp"
#include "font.hpp"
#include "project_info.hpp"
#include "wad_manager.hpp"
#include "gui_renderer.hpp"

#ifdef _WIN32
#include <windows.h>
#include <shlobj.h>
#endif

static ankerl::unordered_dense::map<std::string, std::string> s_skyFlatToTexture{
    {"F_SKY1", "SKY1"},
    {"F_SKY2", "SKY2"},
    {"F_SKY3", "SKY3"},
};

LumpTexture utils::tryGetSkyLine(const doom::Map& map, const doom::Sector* sec, const std::string& fallback) {
    const doom::Linedef* skyline = nullptr;
    if (sec->floorsky & doom::PL_SKYFLAT_LINE) {
        skyline = &map.m_linedefs[sec->floorsky & ~doom::PL_SKYFLAT_LINE];
    } else if (sec->ceilingsky & doom::PL_SKYFLAT_LINE) {
        skyline = &map.m_linedefs[sec->ceilingsky & ~doom::PL_SKYFLAT_LINE];
    }
    auto res = skyline ? map.m_sidedefs[skyline->sidenum[0]].toptexture
                       : WadManager::get()->getTexture(s_skyFlatToTexture[fallback]);
    if (!res.m_texture) {
        return WadManager::get()->getTexture(s_skyFlatToTexture[fallback]);
    }
    return res;
}

LumpTexture utils::tryGetFloorSkyLine(const doom::Map& map, const doom::Sector* sec, const std::string& fallback) {
    const doom::Linedef* skyline = nullptr;
    if (sec->floorsky & doom::PL_SKYFLAT_LINE) {
        skyline = &map.m_linedefs[sec->floorsky & ~doom::PL_SKYFLAT_LINE];
    }
    auto res = skyline ? map.m_sidedefs[skyline->sidenum[0]].toptexture
                       : WadManager::get()->getTexture(s_skyFlatToTexture[fallback]);
    if (!res.m_texture) {
        return WadManager::get()->getTexture(s_skyFlatToTexture[fallback]);
    }
    return res;
}

LumpTexture utils::tryGetCeilingSkyLine(const doom::Map& map, const doom::Sector* sec, const std::string& fallback) {
    const doom::Linedef* skyline = nullptr;
    if (sec->ceilingsky & doom::PL_SKYFLAT_LINE) {
        skyline = &map.m_linedefs[sec->ceilingsky & ~doom::PL_SKYFLAT_LINE];
    }
    auto res = skyline ? map.m_sidedefs[skyline->sidenum[0]].toptexture
                       : WadManager::get()->getTexture(s_skyFlatToTexture[fallback]);
    if (!res.m_texture) {
        return WadManager::get()->getTexture(s_skyFlatToTexture[fallback]);
    }
    return res;
}

bool utils::isSky(const std::string& name) {
    return s_skyFlatToTexture.contains(name);
}

void utils::drawFullScreenQuad(nvrhi::ICommandList* cmd, nvrhi::GraphicsState& state) {
    auto deviceManager = App::get()->getDeviceManager();
    static nvrhi::BufferHandle vertexBuffer = nullptr, indexBuffer = nullptr;
    if (!vertexBuffer) {
        std::array<Vertex, 4> vertices{Vertex{{-1.0f, -1.0f, 0.0f}, {0.0f, 1.0f}},
                                       {{1.0f, -1.0f, 0.0f}, {1.0f, 1.0f}},
                                       {{1.0f, 1.0f, 0.0f}, {1.0f, 0.0f}},
                                       {{-1.0f, 1.0f, 0.0f}, {0.0f, 0.0f}}};
        std::array<uint32_t, 6> indices{2, 1, 0, 3, 2, 0};

        nvrhi::BufferDesc vertexBufferDesc;
        vertexBufferDesc.byteSize = vertices.size() * sizeof(Vertex);
        vertexBufferDesc.isVertexBuffer = true;
        vertexBufferDesc.debugName = "VertexBuffer";
        vertexBufferDesc.initialState = nvrhi::ResourceStates::CopyDest;
        vertexBuffer = deviceManager->getDevice()->createBuffer(vertexBufferDesc);

        cmd->beginTrackingBufferState(vertexBuffer, nvrhi::ResourceStates::CopyDest);
        cmd->writeBuffer(vertexBuffer, vertices.data(), vertices.size() * sizeof(Vertex));
        cmd->setPermanentBufferState(vertexBuffer, nvrhi::ResourceStates::VertexBuffer);

        nvrhi::BufferDesc indexBufferDesc;
        indexBufferDesc.byteSize = indices.size() * sizeof(uint32_t);
        indexBufferDesc.isIndexBuffer = true;
        indexBufferDesc.debugName = "IndexBuffer";
        indexBufferDesc.initialState = nvrhi::ResourceStates::CopyDest;
        indexBuffer = deviceManager->getDevice()->createBuffer(indexBufferDesc);

        cmd->beginTrackingBufferState(indexBuffer, nvrhi::ResourceStates::CopyDest);
        cmd->writeBuffer(indexBuffer, indices.data(), indices.size() * sizeof(uint32_t));
        cmd->setPermanentBufferState(indexBuffer, nvrhi::ResourceStates::IndexBuffer);
    }

    state.vertexBuffers = {{vertexBuffer, 0, 0}};
    state.indexBuffer = {indexBuffer, nvrhi::Format::R32_UINT, 0};
    cmd->setGraphicsState(state);
    nvrhi::DrawArguments args;
    args.setVertexCount(6);
    cmd->drawIndexed(args);
}

int utils::icompare(std::string_view a, std::string_view b) {
    auto tolower = [](unsigned char c) { return std::tolower(c); };

    auto mismatch = std::mismatch(
        a.begin(), a.end(), b.begin(), b.end(), [&](char ac, char bc) { return tolower(ac) == tolower(bc); });

    if (mismatch.first != a.end() && mismatch.second != b.end()) {
        auto ca = tolower(*mismatch.first);
        auto cb = tolower(*mismatch.second);
        return (ca < cb) ? -1 : 1;
    }

    if (a.size() < b.size()) return -1;
    if (a.size() > b.size()) return 1;
    return 0;
}

static bool tryPath(const std::filesystem::path& path) {
    std::error_code ec;
    std::filesystem::create_directories(path, ec);
    if (ec) {
        return false;
    }
    return true;
}

inline std::filesystem::path utils::getAppDirectory(AppDirectory type) {
    constexpr std::string_view appName = project::NAME;

#ifdef _WIN32

    {
        PWSTR path = nullptr;

        const KNOWNFOLDERID& folder = (type == AppDirectory::Config) ? FOLDERID_RoamingAppData : FOLDERID_LocalAppData;

        if (SUCCEEDED(SHGetKnownFolderPath(folder, KF_FLAG_DEFAULT, nullptr, &path))) {
            std::filesystem::path result(path);
            CoTaskMemFree(path);
            return result / appName;
        }
    }

    if (const char* appData = std::getenv(type == AppDirectory::Config ? "APPDATA" : "LOCALAPPDATA")) {
        return std::filesystem::path(appData) / appName;
    }

#elif defined(__APPLE__)

    if (const char* home = std::getenv("HOME")) {
        return std::filesystem::path(home) / "Library" / "Application Support" / appName;
    }

#else

    if (type == AppDirectory::Config) {
        if (const char* xdg = std::getenv("XDG_CONFIG_HOME")) {
            auto path = std::filesystem::path(xdg) / appName;
            if (tryPath(path)) return path;
        }
    } else {
        if (const char* xdg = std::getenv("XDG_DATA_HOME")) {
            auto path = std::filesystem::path(xdg) / appName;
            if (tryPath(path)) return path;
        }
    }

    if (const char* home = std::getenv("HOME")) {
        auto path = std::filesystem::path(home) / (type == AppDirectory::Config ? ".config" : ".local/share") / appName;
        if (tryPath(path)) return path;
    }

#endif

    auto path = std::filesystem::current_path() / appName;
    if (tryPath(path)) return path;
    throw std::runtime_error("Cannot access any valid path");
}

std::filesystem::path utils::getWadDirectory(AppDirectory kind) {
    std::filesystem::path ret = getAppDirectory(kind);
    auto& list = WadManager::get()->getWadList();

    for (auto it = list.rbegin(); it != list.rend(); it++) {
        wad::Wad* wad = *it;
        std::filesystem::path wadP = wad->getPath();
        ret /= wadP.filename().stem();
    }

    if (tryPath(ret)) return ret;
    throw std::runtime_error("Cannot access any valid path");
}

std::filesystem::path utils::saveFilePath(std::string_view name, int idx, int page, int pageMax) {
    std::filesystem::path path = utils::getWadDirectory(utils::AppDirectory::Data);
    int id = idx + (page * pageMax);
    std::string filename = std::format("{}_{}.dpps", id, name);
    return path / filename;
}

bool utils::partialView() {
    return App::get()->getRenderer()->getViewHeight() !=
        App::get()->getRenderer()->getFramebuffer()->getFramebufferInfo().height;
}

bool utils::isKeybindPressed(Keybind key, Input& input) {
    auto& v = settings::getKeyFor(key);
    for (auto variant : v) {
        if (std::holds_alternative<Key>(variant) && input.isKeyPressed(std::get<Key>(variant))) {
            return true;
        }
        if (std::holds_alternative<MouseButton>(variant) && input.isMousePressed(std::get<MouseButton>(variant))) {
            return true;
        }
    }
    return false;
}

bool utils::isKeybindReleased(Keybind key, Input& input) {
    auto& v = settings::getKeyFor(key);
    for (auto variant : v) {
        if (std::holds_alternative<Key>(variant) && input.isKeyReleased(std::get<Key>(variant))) {
            return true;
        }
        if (std::holds_alternative<MouseButton>(variant) && input.isMouseReleased(std::get<MouseButton>(variant))) {
            return true;
        }
    }
    return false;
}

bool utils::isKeybindHeld(Keybind key, Input& input) {
    auto& v = settings::getKeyFor(key);
    for (auto variant : v) {
        if (std::holds_alternative<Key>(variant) && input.isKeyHeld(std::get<Key>(variant))) {
            return true;
        }
        if (std::holds_alternative<MouseButton>(variant) && input.isMouseHeld(std::get<MouseButton>(variant))) {
            return true;
        }
    }
    return false;
}

bool utils::isKeybindPressed(Keybind key) {
    return isKeybindPressed(key, App::get()->getInput());
}

bool utils::isKeybindReleased(Keybind key) {
    return isKeybindReleased(key, App::get()->getInput());
}

bool utils::isKeybindHeld(Keybind key) {
    return isKeybindHeld(key, App::get()->getInput());
}

void utils::drawString(
    GUIRenderer& guiRenderer, int cx, int cy, PatchTranslation flags, std::string_view string, int spacing) {
    auto& font = Font::getHudFont();

    glm::vec4 color{0, 0, 0, 0};

    for (size_t i = 0; i < string.size(); ++i) {
        char c = string[i];

        // Begin/end coloring:
        // \c(RRGGBB) starts a color
        // \c ends the current color
        if (c == '\\' && i + 1 < string.size() && string[i + 1] == 'c') {
            i += 2;

            if (i < string.size() && string[i] == '(') {
                // \c(RRGGBB)
                if (i + 7 < string.size() && string[i + 7] == ')') {
                    auto hex = [](char c) -> int {
                        if (c >= '0' && c <= '9') return c - '0';
                        if (c >= 'a' && c <= 'f') return c - 'a' + 10;
                        if (c >= 'A' && c <= 'F') return c - 'A' + 10;
                        return -1;
                    };

                    int r = hex(string[i + 1]);
                    int rg = hex(string[i + 2]);
                    int g = hex(string[i + 3]);
                    int gb = hex(string[i + 4]);
                    int b = hex(string[i + 5]);
                    int ba = hex(string[i + 6]);

                    if (r >= 0 && rg >= 0 && g >= 0 && gb >= 0 && b >= 0 && ba >= 0) {
                        color = glm::vec4{(r * 16 + rg) / 255.0f, (g * 16 + gb) / 255.0f, (b * 16 + ba) / 255.0f, 1.0f};

                        i += 7; // Skip the ')'
                        continue;
                    }
                }
            }

            // Plain \c means "end coloring".
            color = glm::vec4{0, 0, 0, 0};
            --i; // account for the loop increment
            continue;
        }

        c = toupper(static_cast<unsigned char>(c)) - HU_FONTSTART;
        if (c < 0 || c > HU_FONTSIZE) {
            cx += font.m_spaceWidth;
            continue;
        }

        int w = font.m_textures[c].m_patch->m_width;
        if (cx + w > 320) break;

        guiRenderer.drawTexture(cx, cy, font.m_textures[c], false, flags, color);

        cx += w + spacing;
    }
}

std::string utils::stripColorCodes(std::string_view string) {
    std::string result;
    result.reserve(string.size());

    for (size_t i = 0; i < string.size(); ++i) {
        // Begin/end coloring:
        // \c(RRGGBB) starts a color
        // \c ends the current color
        if (string[i] == '\\' && i + 1 < string.size() && string[i + 1] == 'c') {
            i += 2;

            if (i < string.size() && string[i] == '(') {
                // \c(RRGGBB)
                if (i + 7 < string.size() && string[i + 7] == ')') {
                    auto hex = [](char c) -> int {
                        if (c >= '0' && c <= '9') return c - '0';
                        if (c >= 'a' && c <= 'f') return c - 'a' + 10;
                        if (c >= 'A' && c <= 'F') return c - 'A' + 10;
                        return -1;
                    };

                    int r = hex(string[i + 1]);
                    int rg = hex(string[i + 2]);
                    int g = hex(string[i + 3]);
                    int gb = hex(string[i + 4]);
                    int b = hex(string[i + 5]);
                    int ba = hex(string[i + 6]);

                    if (r >= 0 && rg >= 0 && g >= 0 && gb >= 0 && b >= 0 && ba >= 0) {
                        i += 7; // Skip ')'
                        continue;
                    }
                }
            }

            // Plain \c means "end coloring".
            --i; // account for the loop increment
            continue;
        }

        result += string[i];
    }

    return result;
}