#pragma once

#include "BS_thread_pool.hpp"
#include "doom/map_types.hpp"
#include "engine/render/buffer.hpp"
#include "engine/render/stretch.hpp"
#include "settings.hpp"
#include "wm_types.hpp"
#include <functional>

class GUIRenderer;

namespace utils {

LumpTexture tryGetFloorSkyLine(doom::Game& game, const doom::Sector* sec, const std::string& fallback);
LumpTexture tryGetCeilingSkyLine(doom::Game& game, const doom::Sector* sec, const std::string& fallback);
bool isSky(const std::string& name);
bool partialView();

int icompare(std::string_view a, std::string_view b);

inline BS::light_thread_pool& getThreadPool() {
    static BS::light_thread_pool pool;
    return pool;
}

std::string expandLongPath(const std::string& path);

enum class AppDirectory { Config, Data };
std::filesystem::path getAppDirectory(AppDirectory kind);
std::filesystem::path getWadDirectory(AppDirectory kind);
std::filesystem::path saveFilePath(std::string_view name, int idx, int page, int pageMax);

bool isKeybindPressed(Keybind key, Input& input);
bool isKeybindReleased(Keybind key, Input& input);
bool isKeybindHeld(Keybind key, Input& input);

void drawString(
    GUIRenderer& guiRenderer, int cx, int cy, PatchTranslation flags, std::string_view string, int spacing = 0);
std::string stripColorCodes(std::string_view string);

Buffer getConstantBuffer(DeviceManager* device,
                         size_t size,
                         void* data = nullptr,
                         nvrhi::CpuAccessMode accessMode = nvrhi::CpuAccessMode::None,
                         const std::string& debugName = "");

template <typename T>
Buffer getConstantBuffer(DeviceManager* device,
                         T* data = nullptr,
                         nvrhi::CpuAccessMode accessMode = nvrhi::CpuAccessMode::None,
                         const std::string& debugName = "") {
    return getConstantBuffer(device, sizeof(T), data, accessMode, debugName);
}

Buffer getStructuredBuffer(DeviceManager* device,
                           size_t elemSize,
                           size_t size,
                           void* data = nullptr,
                           nvrhi::CpuAccessMode accessMode = nvrhi::CpuAccessMode::None,
                           const std::string& debugName = "");

template <typename T>
Buffer getStructuredBuffer(DeviceManager* device,
                           size_t size,
                           T* data = nullptr,
                           nvrhi::CpuAccessMode accessMode = nvrhi::CpuAccessMode::None,
                           const std::string& debugName = "") {
    return getStructuredBuffer(device, sizeof(T), size, data, accessMode, debugName);
}

ImGuiKey keyToImGuiKey(Key key);

[[noreturn]] void abort(const std::string& message);

// NSM helper routine for some of the streaming audio
void resampleStream(void* dest,
                    unsigned nsamp,
                    std::move_only_function<void(void* dest, unsigned nsamp)> proc,
                    unsigned sratein,
                    unsigned srateout); // assumes 16 bit signed interleaved stereo

std::string vanillaMapLumpName(int episode, int map, bool map99);

}