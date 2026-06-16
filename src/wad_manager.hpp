#pragma once

#include "engine/render/texture.hpp"
#include "nvrhi/nvrhi.h"
#include "wad/wad.hpp"

#include <optional>

struct SpriteEntry {
    wad::LumpEntry* m_lump = nullptr;
    wad::Patch* m_patch = nullptr;
    std::shared_ptr<Texture> m_texture = nullptr;
};

struct LumpTexture {
    std::string m_name;
    std::shared_ptr<Texture> m_texture = nullptr;
    uint16_t m_textureTableIndex = 0;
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

    void loadMap(wad::Map& map);
    std::vector<wad::Map>& getMaps();
    const std::vector<SpriteEntry>& getSprites();
    const std::vector<wad::Switch>& getSwitchList();

    LumpTexture getTexture(const std::string& name);

    std::shared_ptr<Texture> getPalettesTexture();
    std::shared_ptr<Texture> getColormapTexture();
    nvrhi::DescriptorTableHandle getSpriteTable();
    nvrhi::DescriptorTableHandle getTextureTable();

private:
    WadManager() = default;

    std::vector<uint16_t> getTextureAsIndices(const std::string& name, size_t* outWidth = nullptr, size_t* outHeight = nullptr, std::string* outName = nullptr);
    std::vector<uint16_t> getTextureAsIndices(wad::Wad& source, wad::MapTexture& texture);

private:
    std::optional<wad::Wad> m_iwad{};
    std::vector<wad::Wad> m_pwads{};
    std::unordered_map<std::string, LumpTexture> m_cachedTextures;
    std::vector<SpriteEntry> m_cachedSprites;
    std::vector<wad::Switch> m_switchList;
    std::shared_ptr<Texture> m_palettesTexture = nullptr;
    std::shared_ptr<Texture> m_colormapTexture = nullptr;
    nvrhi::DescriptorTableHandle m_spriteTable = nullptr;
    nvrhi::DescriptorTableHandle m_textureTable = nullptr;
};