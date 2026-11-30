#pragma once

#include "doom/defs.hpp"
#include "doom/type.hpp"
#include "engine/render/buffer.hpp"
#include "engine/render/texture.hpp"
#include "shaders.hpp"
#include "wad/wad.hpp"
#include "wm_types.hpp"

struct SpriteGPUData {
    Buffer spriteDefBuffer;
    Buffer spriteDataBuffer;
    std::vector<size_t> spriteRanges;
};

namespace doom {
class Game;
}

class WadManager {
public:
    static WadManager* get() { return s_instance; }

    WadManager();
    ~WadManager();

    void loadIWAD(const std::string& path);
    void loadPWAD(const std::string& path);

    void clear();

    bool hasMaps();
    bool lumpExists(const std::string& name);
    bool pwadLumpExists(const std::string& name);

    void loadMap(wad::Map& map);
    std::vector<wad::Map*>& getMaps();
    const std::vector<SpriteEntry>& getSprites();
    const std::vector<wad::Switch>& getSwitchList();
    std::vector<AnimationEntry>& getAnimationList();
    std::vector<std::string> getDehackedLumps();

    LumpTexture getWallTexture(const std::string& name);
    LumpTexture getFlatTexture(const std::string& name);
    LumpTexture getPatchTexture(const std::string& name);

    std::optional<SoundEntry> getSound(const std::string& name);

    std::shared_ptr<Texture> getPalettesTexture();
    glm::vec3 getPaletteColor(uint8_t index);
    std::shared_ptr<Texture> getColormapTexture();
    std::shared_ptr<Texture> getFuzzyTexture();
    nvrhi::DescriptorTableHandle getSpriteTable();
    nvrhi::DescriptorTableHandle getTextureTable();
    Buffer getTextureInfo();
    std::vector<wad::Wad*>& getWadList();

    std::vector<char> getLumpData(const std::string& name);
    size_t getLumpSize(const std::string& name);

    doom::GameMode getGameMode();
    doom::Mission getMission();
    std::optional<doom::CompLevel> getWadCompLevel();
    wad::Map* getMap(const std::string& lumpName);
    Preferences getWadPreferences();
    const SpriteGPUData& getSpriteGPUData(doom::Game& game);

private:
    LumpTexture getTextureInternal(
        const std::string& name,
        const std::string& cacheName,
        LumpTexture::Source source,
        std::function<std::vector<uint16_t>(const std::string&, size_t&, size_t&, std::string&, const wad::Patch*&)> provider);

    std::vector<uint16_t> getWallTextureAsIndices(const std::string& name,
                                                  size_t* outWidth = nullptr,
                                                  size_t* outHeight = nullptr,
                                                  std::string* outName = nullptr,
                                                  const wad::Patch** outPatch = nullptr);
    std::vector<uint16_t> getPatchAsIndices(const std::string& name,
                                            const wad::Patch*& outPatch,
                                            size_t* outWidth = nullptr,
                                            size_t* outHeight = nullptr,
                                            std::string* outName = nullptr);
    std::vector<uint16_t> getFlatAsIndices(const std::string& name,
                                           size_t* outWidth = nullptr,
                                           size_t* outHeight = nullptr,
                                           std::string* outName = nullptr);

    std::vector<uint16_t> getMapTextureAsIndices(wad::Wad& source, wad::MapTexture& texture);

    std::optional<AnimationEntry> getAnimation(const wad::AnimDef& anim,
                                               const std::vector<const wad::MapTexture*>& allTextures,
                                               const std::vector<std::pair<std::string, const wad::Flat*>>& allFlats);

    void clearInternal();

private:
    std::optional<wad::Wad> m_iwad{};
    std::vector<wad::Wad> m_pwads{};
    std::unordered_map<std::string, LumpTexture> m_cachedTextures;
    std::unordered_map<std::string, SoundEntry> m_cachedSounds;
    std::vector<SpriteEntry> m_cachedSprites;
    std::vector<wad::Switch> m_switchList;
    std::vector<AnimationEntry> m_cachedAnimations;
    std::vector<wad::Wad*> m_wadList;
    std::vector<wad::Map*> m_mapList;
    std::shared_ptr<Texture> m_palettesTexture = nullptr;
    std::shared_ptr<Texture> m_colormapTexture = nullptr;
    std::shared_ptr<Texture> m_fuzzyTexture = nullptr;
    nvrhi::DescriptorTableHandle m_spriteTable = nullptr;
    nvrhi::DescriptorTableHandle m_textureTable = nullptr;
    doom::GameMode m_gameMode = doom::indetermined;
    doom::Mission m_mission = doom::Mission::none;
    std::optional<Preferences> m_wadPreferences;
    SpriteGPUData m_spriteGPUData;
    Buffer m_textureInfo;

    static WadManager* s_instance;
};