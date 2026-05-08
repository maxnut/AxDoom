#pragma once

#include "engine/render/texture.hpp"
#include "wad/wad.hpp"

#include <optional>

struct SpriteEntry {
    wad::LumpEntry* m_lump = nullptr;
    wad::Patch* m_patch = nullptr;
    std::shared_ptr<Texture> m_texture = nullptr;
};

struct LumpTexture {
    wad::LumpEntry* m_lump = nullptr;
    std::shared_ptr<Texture> m_texture = nullptr;
};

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
    const std::vector<SpriteEntry>& getSprites();

    LumpTexture getTexture(const std::string& name);

private:
    WadManager() = default;

    std::optional<wad::Wad> m_iwad;
    std::vector<wad::Wad> m_pwads;

    std::unordered_map<std::string, LumpTexture> m_cachedTextures;

    std::vector<SpriteEntry> m_cachedSprites;
};