#pragma once

#include "doom/defs.hpp"
#include "doom/type.hpp"
#include "engine/render/texture.hpp"
#include "nvrhi/nvrhi.h"
#include "wad/wad.hpp"
#undef PlaySound
#include "raudio/raudio.h"

#include <optional>

struct SpriteEntry {
    wad::LumpEntry* m_lump = nullptr;
    wad::Patch* m_patch = nullptr;
    std::shared_ptr<Texture> m_texture = nullptr;
};

struct LumpTexture {
    std::string m_name = "";
    std::shared_ptr<Texture> m_texture = nullptr;
    const wad::Patch* m_patch = nullptr;
    uint16_t m_textureTableIndex = 0;
};

struct AnimationEntry {
    std::vector<LumpTexture> m_frames;
    std::vector<uint32_t> m_previousFrames;
    int m_speed = 0;
    bool m_isTexture = false;
    ;
};

struct SoundEntry {
    SoundEntry() = default;
    SoundEntry(const wad::Sound& sound);

    Sound m_sound{};
};

struct Preferences {
    bool m_mapInfo = false;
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
    bool lumpExists(const std::string& name);
    bool pwadLumpExists(const std::string& name);

    void loadMap(wad::Map& map);
    std::vector<wad::Map*>& getMaps();
    const std::vector<SpriteEntry>& getSprites();
    const std::vector<wad::Switch>& getSwitchList();
    std::vector<AnimationEntry>& getAnimationList();
    std::vector<std::string> getDehackedLumps();

    LumpTexture getTexture(const std::string& name);
    std::optional<SoundEntry> getSound(const std::string& name);

    std::shared_ptr<Texture> getPalettesTexture();
    std::shared_ptr<Texture> getColormapTexture();
    nvrhi::DescriptorTableHandle getSpriteTable();
    nvrhi::DescriptorTableHandle getTextureTable();
    std::vector<wad::Wad*>& getWadList();

    std::vector<char> getLumpData(const std::string& name);

    doom::GameMode getGameMode();
    std::optional<doom::CompLevel> getWadCompLevel();
    wad::Map* getMap(int episode, int map);
    Preferences getWadPreferences();

private:
    WadManager() = default;

    std::vector<uint16_t> getTextureAsIndices(const std::string& name,
                                              size_t* outWidth = nullptr,
                                              size_t* outHeight = nullptr,
                                              std::string* outName = nullptr,
                                              const wad::Patch** outPatch = nullptr);
    std::vector<uint16_t> getTextureAsIndices(wad::Wad& source, wad::MapTexture& texture);

    std::optional<AnimationEntry>
    getAnimation(const wad::AnimDef& anim,
                 ankerl::unordered_dense::map<std::string, const wad::MapTexture*> allTextures,
                 ankerl::unordered_dense::map<std::string, const wad::Flat*> allFlats);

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
    nvrhi::DescriptorTableHandle m_spriteTable = nullptr;
    nvrhi::DescriptorTableHandle m_textureTable = nullptr;
    doom::GameMode m_gameMode = doom::indetermined;
    std::optional<Preferences> m_wadPreferences;
};