#pragma once

#include "engine/render/texture.hpp"
#include "wad/wad.hpp"

#include <optional>

class WadManager {

public:
    static WadManager* get() {
        static WadManager instance;
        return &instance;
    }

    void loadIWAD(const std::string& path);
    void loadPWAD(const std::string& path);

    void clear();

    bool hasMaps();

    const wad::Map* getMap(int idx);
    const std::vector<wad::Map>& getMaps();
    const std::vector<std::pair<wad::LumpEntry*, wad::Patch*>>& getSprites();

    std::shared_ptr<Texture> getTexture(const std::string& name);

private:
    WadManager() = default;

    std::optional<wad::Wad> m_iwad;
    std::vector<wad::Wad> m_pwads;

    std::unordered_map<std::string, std::shared_ptr<Texture>> m_cachedTextures;
    std::vector<std::pair<wad::LumpEntry*, wad::Patch*>> m_cachedSprites;
};