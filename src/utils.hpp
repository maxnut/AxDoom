#pragma once

#include "BS_thread_pool.hpp"
#include "doom/map_types.hpp"
#include "engine/render/stretch.hpp"
#include "settings.hpp"
#include "wm_types.hpp"

class GUIRenderer;

namespace utils {

LumpTexture tryGetSkyLine(const doom::Map& map, const doom::Sector* sec, const std::string& fallback);
LumpTexture tryGetFloorSkyLine(const doom::Map& map, const doom::Sector* sec, const std::string& fallback);
LumpTexture tryGetCeilingSkyLine(const doom::Map& map, const doom::Sector* sec, const std::string& fallback);
bool isSky(const std::string& name);
bool partialView();
void drawFullScreenQuad(nvrhi::ICommandList* cmd, nvrhi::GraphicsState& state);

int icompare(std::string_view a, std::string_view b);

inline BS::light_thread_pool& getThreadPool() {
    static BS::light_thread_pool pool;
    return pool;
}

enum class AppDirectory { Config, Data };
std::filesystem::path getAppDirectory(AppDirectory kind);
std::filesystem::path getWadDirectory(AppDirectory kind);
std::filesystem::path saveFilePath(std::string_view name, int idx, int page, int pageMax);

bool isKeybindPressed(Keybind key, Input& input);
bool isKeybindReleased(Keybind key, Input& input);
bool isKeybindHeld(Keybind key, Input& input);
bool isKeybindPressed(Keybind key);
bool isKeybindReleased(Keybind key);
bool isKeybindHeld(Keybind key);

void drawString(GUIRenderer& guiRenderer, int cx, int cy, PatchTranslation flags, std::string_view string, int spacing = 0);
std::string stripColorCodes(std::string_view string);

}