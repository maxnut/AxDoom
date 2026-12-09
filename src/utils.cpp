#include "utils.hpp"
#include "doom/game.hpp"
#include "doom/specials.hpp"
#include "app.hpp"
#include "font.hpp"
#include "project_info.hpp"
#include "wad_manager.hpp"
#include "gui_renderer.hpp"
#include "wm_types.hpp"

#ifdef _WIN32
#include <windows.h>
#include <shlobj.h>
#endif

LumpTexture utils::tryGetFloorSkyLine(doom::Game& game, const doom::Sector* sec, const std::string& fallback) {
    const auto& map = game.m_map;

    const doom::Linedef* skyline = nullptr;
    if (sec->floorsky & doom::PL_SKYFLAT_LINE) {
        skyline = &map.m_linedefs[sec->floorsky & ~doom::PL_SKYFLAT_LINE];
    }

    LumpTexture res{};
    if (skyline) res = map.m_sidedefs[skyline->sidenum[0]].toptexture;
    if (!res.m_texture) {
        res = isSky(fallback) ? game.m_mapInfoManager.getSkyTexture() : WadManager::get()->getFlatTexture(fallback);
    }
    return res;
}

LumpTexture utils::tryGetCeilingSkyLine(doom::Game& game, const doom::Sector* sec, const std::string& fallback) {
    const auto& map = game.m_map;

    const doom::Linedef* skyline = nullptr;
    if (sec->ceilingsky & doom::PL_SKYFLAT_LINE) {
        skyline = &map.m_linedefs[sec->ceilingsky & ~doom::PL_SKYFLAT_LINE];
    }

    LumpTexture res{};
    if (skyline) res = map.m_sidedefs[skyline->sidenum[0]].toptexture;
    if (!res.m_texture) {
        res = isSky(fallback) ? game.m_mapInfoManager.getSkyTexture() : WadManager::get()->getFlatTexture(fallback);
    }
    return res;
}

bool utils::isSky(const std::string& name) {
    return name == "F_SKY1";
}

std::string utils::expandLongPath(const std::string& path) {
#ifdef _WIN32
    if (path.empty()) return path;

    int wlen = MultiByteToWideChar(CP_UTF8, 0, path.c_str(), (int)path.size(), nullptr, 0);
    if (wlen <= 0) return path;
    std::wstring wide(wlen, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, path.c_str(), (int)path.size(), wide.data(), wlen);

    DWORD needed = GetLongPathNameW(wide.c_str(), nullptr, 0);
    if (needed == 0) return path;

    std::wstring longWide(needed, L'\0');
    DWORD written = GetLongPathNameW(wide.c_str(), longWide.data(), needed);
    if (written == 0 || written >= needed) return path;
    longWide.resize(written);

    int ulen = WideCharToMultiByte(CP_UTF8, 0, longWide.c_str(), (int)longWide.size(), nullptr, 0, nullptr, nullptr);
    if (ulen <= 0) return path;
    std::string out(ulen, '\0');
    WideCharToMultiByte(CP_UTF8, 0, longWide.c_str(), (int)longWide.size(), out.data(), ulen, nullptr, nullptr);
    return out;
#else
    return path;
#endif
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
    std::string filename = std::format("{}_{}.axds", id, name);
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

void utils::drawString(
    GUIRenderer& guiRenderer, int cx, int cy, PatchTranslation flags, std::string_view string, int spacing) {
    auto& font = Font::getHudFont();

    glm::vec4 color{0, 0, 0, 0};

    for (size_t i = 0; i < string.size(); ++i) {
        char c = string[i];

        // \c(RRGGBB) starts a color
        // \c ends the current color
        if (c == '\\' && i + 1 < string.size() && string[i + 1] == 'c') {
            i += 2;

            if (i < string.size() && string[i] == '(') {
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

                        i += 7;
                        continue;
                    }
                }
            }

            color = glm::vec4{0, 0, 0, 0};
            --i;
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
        // \c(RRGGBB) starts a color
        // \c ends the current color
        if (string[i] == '\\' && i + 1 < string.size() && string[i + 1] == 'c') {
            i += 2;

            if (i < string.size() && string[i] == '(') {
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
                        i += 7;
                        continue;
                    }
                }
            }

            --i;
            continue;
        }

        result += string[i];
    }

    return result;
}

Buffer utils::getConstantBuffer(
    DeviceManager* device, size_t size, void* data, nvrhi::CpuAccessMode accessMode, const std::string& debugName) {
    nvrhi::BufferDesc cbDesc;
    cbDesc.byteSize = size;
    cbDesc.debugName = debugName;
    cbDesc.isConstantBuffer = true;
    cbDesc.cpuAccess = accessMode;
    cbDesc.initialState = nvrhi::ResourceStates::ConstantBuffer;
    cbDesc.keepInitialState = true;
    auto handle = device->getDevice()->createBuffer(cbDesc);
    Buffer buffer(handle, device);
    if (data) {
        nvrhi::CommandListHandle cmd = device->getCommandList();
        buffer.write(cmd, data, size);
    }
    return buffer;
}

Buffer utils::getStructuredBuffer(DeviceManager* device,
                                  size_t elemSize,
                                  size_t size,
                                  void* data,
                                  nvrhi::CpuAccessMode accessMode,
                                  const std::string& debugName) {
    nvrhi::BufferDesc desc;
    desc.byteSize = elemSize * size;
    desc.structStride = elemSize;
    desc.canHaveRawViews = false;
    desc.canHaveUAVs = false;
    desc.debugName = debugName;
    desc.initialState = nvrhi::ResourceStates::ShaderResource;
    desc.keepInitialState = true;
    desc.cpuAccess = accessMode;
    auto handle = device->getDevice()->createBuffer(desc);
    Buffer buffer(handle, device);
    if (data) {
        nvrhi::CommandListHandle cmd = device->getCommandList();
        buffer.write(cmd, data, elemSize * size);
    }
    return buffer;
}

ImGuiKey utils::keyToImGuiKey(Key key) {
    switch (key) {
    case Key::Tab:
        return ImGuiKey_Tab;
    case Key::Left:
        return ImGuiKey_LeftArrow;
    case Key::Right:
        return ImGuiKey_RightArrow;
    case Key::Up:
        return ImGuiKey_UpArrow;
    case Key::Down:
        return ImGuiKey_DownArrow;
    case Key::Page_up:
        return ImGuiKey_PageUp;
    case Key::Page_down:
        return ImGuiKey_PageDown;
    case Key::Home:
        return ImGuiKey_Home;
    case Key::End:
        return ImGuiKey_End;
    case Key::Insert:
        return ImGuiKey_Insert;
    case Key::Delete:
        return ImGuiKey_Delete;
    case Key::Backspace:
        return ImGuiKey_Backspace;
    case Key::Space:
        return ImGuiKey_Space;
    case Key::Enter:
        return ImGuiKey_Enter;
    case Key::Escape:
        return ImGuiKey_Escape;
    case Key::Apostrophe:
        return ImGuiKey_Apostrophe;
    case Key::Comma:
        return ImGuiKey_Comma;
    case Key::Minus:
        return ImGuiKey_Minus;
    case Key::Period:
        return ImGuiKey_Period;
    case Key::Slash:
        return ImGuiKey_Slash;
    case Key::Semicolon:
        return ImGuiKey_Semicolon;
    case Key::Equal:
        return ImGuiKey_Equal;
    case Key::Left_bracket:
        return ImGuiKey_LeftBracket;
    case Key::Backslash:
        return ImGuiKey_Backslash;
    case Key::Right_bracket:
        return ImGuiKey_RightBracket;
    case Key::Grave_accent:
        return ImGuiKey_GraveAccent;
    case Key::Caps_lock:
        return ImGuiKey_CapsLock;
    case Key::Scroll_lock:
        return ImGuiKey_ScrollLock;
    case Key::Num_lock:
        return ImGuiKey_NumLock;
    case Key::Print_screen:
        return ImGuiKey_PrintScreen;
    case Key::Pause:
        return ImGuiKey_Pause;
    case Key::Kp_0:
        return ImGuiKey_Keypad0;
    case Key::Kp_1:
        return ImGuiKey_Keypad1;
    case Key::Kp_2:
        return ImGuiKey_Keypad2;
    case Key::Kp_3:
        return ImGuiKey_Keypad3;
    case Key::Kp_4:
        return ImGuiKey_Keypad4;
    case Key::Kp_5:
        return ImGuiKey_Keypad5;
    case Key::Kp_6:
        return ImGuiKey_Keypad6;
    case Key::Kp_7:
        return ImGuiKey_Keypad7;
    case Key::Kp_8:
        return ImGuiKey_Keypad8;
    case Key::Kp_9:
        return ImGuiKey_Keypad9;
    case Key::Kp_decimal:
        return ImGuiKey_KeypadDecimal;
    case Key::Kp_divide:
        return ImGuiKey_KeypadDivide;
    case Key::Kp_multiply:
        return ImGuiKey_KeypadMultiply;
    case Key::Kp_subtract:
        return ImGuiKey_KeypadSubtract;
    case Key::Kp_add:
        return ImGuiKey_KeypadAdd;
    case Key::Kp_enter:
        return ImGuiKey_KeypadEnter;
    case Key::Kp_equal:
        return ImGuiKey_KeypadEqual;
    case Key::Left_shift:
        return ImGuiKey_LeftShift;
    case Key::Left_control:
        return ImGuiKey_LeftCtrl;
    case Key::Left_alt:
        return ImGuiKey_LeftAlt;
    case Key::Left_super:
        return ImGuiKey_LeftSuper;
    case Key::Right_shift:
        return ImGuiKey_RightShift;
    case Key::Right_control:
        return ImGuiKey_RightCtrl;
    case Key::Right_alt:
        return ImGuiKey_RightAlt;
    case Key::Right_super:
        return ImGuiKey_RightSuper;
    case Key::Menu:
        return ImGuiKey_Menu;
    case Key::Zero:
        return ImGuiKey_0;
    case Key::One:
        return ImGuiKey_1;
    case Key::Two:
        return ImGuiKey_2;
    case Key::Three:
        return ImGuiKey_3;
    case Key::Four:
        return ImGuiKey_4;
    case Key::Five:
        return ImGuiKey_5;
    case Key::Six:
        return ImGuiKey_6;
    case Key::Seven:
        return ImGuiKey_7;
    case Key::Eight:
        return ImGuiKey_8;
    case Key::Nine:
        return ImGuiKey_9;
    case Key::A:
        return ImGuiKey_A;
    case Key::B:
        return ImGuiKey_B;
    case Key::C:
        return ImGuiKey_C;
    case Key::D:
        return ImGuiKey_D;
    case Key::E:
        return ImGuiKey_E;
    case Key::F:
        return ImGuiKey_F;
    case Key::G:
        return ImGuiKey_G;
    case Key::H:
        return ImGuiKey_H;
    case Key::I:
        return ImGuiKey_I;
    case Key::J:
        return ImGuiKey_J;
    case Key::K:
        return ImGuiKey_K;
    case Key::L:
        return ImGuiKey_L;
    case Key::M:
        return ImGuiKey_M;
    case Key::N:
        return ImGuiKey_N;
    case Key::O:
        return ImGuiKey_O;
    case Key::P:
        return ImGuiKey_P;
    case Key::Q:
        return ImGuiKey_Q;
    case Key::R:
        return ImGuiKey_R;
    case Key::S:
        return ImGuiKey_S;
    case Key::T:
        return ImGuiKey_T;
    case Key::U:
        return ImGuiKey_U;
    case Key::V:
        return ImGuiKey_V;
    case Key::W:
        return ImGuiKey_W;
    case Key::X:
        return ImGuiKey_X;
    case Key::Y:
        return ImGuiKey_Y;
    case Key::Z:
        return ImGuiKey_Z;
    case Key::F1:
        return ImGuiKey_F1;
    case Key::F2:
        return ImGuiKey_F2;
    case Key::F3:
        return ImGuiKey_F3;
    case Key::F4:
        return ImGuiKey_F4;
    case Key::F5:
        return ImGuiKey_F5;
    case Key::F6:
        return ImGuiKey_F6;
    case Key::F7:
        return ImGuiKey_F7;
    case Key::F8:
        return ImGuiKey_F8;
    case Key::F9:
        return ImGuiKey_F9;
    case Key::F10:
        return ImGuiKey_F10;
    case Key::F11:
        return ImGuiKey_F11;
    case Key::F12:
        return ImGuiKey_F12;
    case Key::F13:
        return ImGuiKey_F13;
    case Key::F14:
        return ImGuiKey_F14;
    case Key::F15:
        return ImGuiKey_F15;
    case Key::F16:
        return ImGuiKey_F16;
    case Key::F17:
        return ImGuiKey_F17;
    case Key::F18:
        return ImGuiKey_F18;
    case Key::F19:
        return ImGuiKey_F19;
    case Key::F20:
        return ImGuiKey_F20;
    case Key::F21:
        return ImGuiKey_F21;
    case Key::F22:
        return ImGuiKey_F22;
    case Key::F23:
        return ImGuiKey_F23;
    case Key::F24:
        return ImGuiKey_F24;
    default:
        return ImGuiKey_None;
    }
}

[[noreturn]] void utils::abort(const std::string& message) {
#ifdef _WIN32
    MessageBoxA(nullptr, message.c_str(), "Fatal Error", MB_OK | MB_ICONERROR | MB_TASKMODAL);
#elif defined(__APPLE__)
    spdlog::error("{}", message);
#elif defined(__linux__)
    spdlog::error("{}", message);
#endif

    std::abort();
}

void utils::resampleStream(void* dest,
                           unsigned nsamp,
                           std::move_only_function<void(void* dest, unsigned nsamp)> proc,
                           unsigned sratein,
                           unsigned srateout) {
    int j = 0;

    short* sout = (short*)dest;

    static short* sin = nullptr;
    static unsigned sinsamp = 0;

    static unsigned remainder = 0;
    unsigned step = (sratein << 16) / (unsigned)srateout;

    unsigned nreq = (step * nsamp + remainder) >> 16;

    if (nreq > sinsamp) {
        sin = (short*)std::realloc(sin, (nreq + 1) * 4);
        if (!sinsamp) // avoid pop when first starting stream
            sin[0] = sin[1] = 0;
        sinsamp = nreq;
    }

    proc(sin + 2, nreq);

    for (unsigned i = 0; i < nsamp; i++) {
        *sout++ = ((unsigned)sin[j + 0] * (0x10000 - remainder) + (unsigned)sin[j + 2] * remainder) >> 16;
        *sout++ = ((unsigned)sin[j + 1] * (0x10000 - remainder) + (unsigned)sin[j + 3] * remainder) >> 16;
        remainder += step;
        j += remainder >> 16 << 1;
        remainder &= 0xffff;
    }
    sin[0] = sin[nreq * 2];
    sin[1] = sin[nreq * 2 + 1];
}

std::string utils::vanillaMapLumpName(int episode, int map, bool map99) {
    return WadManager::get()->getGameMode() == doom::commercial || map99 ? std::format("MAP{:02d}", map)
                                                                         : std::format("E{}M{}", episode, map);
}