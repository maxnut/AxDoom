#pragma once

#include "doom/defs.hpp"
#include "doom/type.hpp"
#include "engine/render/texture.hpp"
#include "wad/wad.hpp"

struct SpriteEntry {
    wad::LumpEntry* m_lump = nullptr;
    wad::Patch* m_patch = nullptr;
    std::shared_ptr<Texture> m_texture = nullptr;
};

struct LumpTexture {
    enum Source { Wall, Flat, Patch, Count } m_source = Count;
    std::string m_name = "";
    std::shared_ptr<Texture> m_texture = nullptr;
    const wad::Patch* m_patch = nullptr;
    uint16_t m_textureTableIndex = UINT16_MAX;
};

struct AnimationEntry {
    std::vector<LumpTexture> m_frames;
    std::vector<uint32_t> m_previousFrames;
    int m_speed = 0;
    bool m_isTexture = false;
};

struct SoundEntry {
    SoundEntry() = default;
    SoundEntry(const wad::Sound& sound);

    Sound m_sound{};
};

struct Preferences {
    bool m_mapInfo = false;
};