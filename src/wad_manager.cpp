#include "wad_manager.hpp"
#include "engine/core/app.hpp"
#include "nvrhi/nvrhi.h"

#include <algorithm>
#include <filesystem>
#include <string>

void WadManager::loadIWAD(const std::string& path) {
    if (!std::filesystem::exists(path))
        return;
    m_iwad.emplace(path);

    m_cachedTextures.clear();
    m_cachedSprites.clear();
    m_switchList.clear();
    m_colormapTexture = nullptr;
    m_palettesTexture = nullptr;
}

void WadManager::loadPWAD(const std::string& path) {
    if (!std::filesystem::exists(path))
        return;
    m_pwads.emplace_back(path);
    
    m_cachedTextures.clear();
    m_cachedSprites.clear();
    m_switchList.clear();
    m_colormapTexture = nullptr;
    m_palettesTexture = nullptr;
}

bool WadManager::hasMaps() {
    if (m_iwad && m_iwad->getMaps().size() > 0)
        return true;

    for (auto& wad : m_pwads) {
        if (wad.getMaps().size() > 0)
            return true;
    }

    return false;
}

std::vector<wad::Map>& WadManager::getMaps() {
    if (m_pwads.size() > 0)
        return m_pwads.back().getMaps();
    return m_iwad->getMaps();
}

void WadManager::loadMap(wad::Map& map) {
    if (m_pwads.size() > 0)
        m_pwads.back().loadMap(map);
    else
        m_iwad->loadMap(map);
}

const std::vector<SpriteEntry>& WadManager::getSprites() {
    if (!m_cachedSprites.empty())
        return m_cachedSprites;

    std::vector<wad::Wad*> wads;
    wads.push_back(&m_iwad.value());

    for (auto& wad : m_pwads)
        wads.push_back(&wad);

    std::reverse(wads.begin(), wads.end());

    const wad::Playpal* palette;

    for (wad::Wad* wad : wads) {
        if (wad->getPalettes().size() > 0) {
            palette = &wad->getPalettes().at(0);
            break;
        }
    }

    for (wad::Wad* wad : wads) {
        for (auto& sprite : wad->getSprites()) {
            // std::vector<unsigned char> pixels = wad->getPatchAsPixels(*sprite.second, *palette);
            std::vector<uint16_t> indices = wad->getPatchAsIndices(*sprite.second);
            auto texture = App::get()->getAssetManager()->getTexture(
                (uint8_t*)indices.data(), sprite.second->m_width, sprite.second->m_height, nvrhi::Format::R16_UINT, 2);
            m_cachedSprites.push_back(SpriteEntry{sprite.first, sprite.second, texture});
        }
    }
    return m_cachedSprites;
}

LumpTexture WadManager::getTexture(const std::string& name) {
    assert(m_iwad);

    if (m_cachedTextures.count(name) > 0)
        return m_cachedTextures.at(name);

    size_t width, height;
    std::string outname;
    std::vector<uint16_t> data = getTextureAsIndices(name, &width, &height, &outname);

    if (data.empty())
        return {};

    auto texture =
        App::get()->getAssetManager()->getTexture((uint8_t*)data.data(), width, height, nvrhi::Format::R16_UINT, 2);
    LumpTexture entry = {outname, texture};
    m_cachedTextures.insert({name, entry});

    return entry;
}

std::vector<uint16_t> WadManager::getTextureAsIndices(const std::string& name, size_t* outWidth, size_t* outHeight, std::string* outName) {
    assert(m_iwad);

    std::vector<uint16_t> data;
    std::string foundName;
    size_t width = 0;
    size_t height = 0;

    std::string nameUpper = name;

    std::transform(name.begin(), name.end(), nameUpper.begin(), ::toupper);

    std::vector<wad::Wad*> wads;
    wads.push_back(&m_iwad.value());

    for (auto& wad : m_pwads)
        wads.push_back(&wad);

    std::reverse(wads.begin(), wads.end());

    for (wad::Wad* wad : wads) {
        bool isLowercase = false;

        if ((isLowercase = wad->getTexture1().m_textures.contains(name), isLowercase) ||
            wad->getTexture1().m_textures.contains(nameUpper)) {
            wad::MapTexture texture = wad->getTexture1().m_textures.at(isLowercase ? name : nameUpper);
            width = texture.m_width;
            height = texture.m_height;
            data = getTextureAsIndices(*wad, texture);
            foundName = isLowercase ? name : nameUpper;

            break;
        } else if ((isLowercase = wad->getTexture2().m_textures.contains(name), isLowercase) ||
                   wad->getTexture2().m_textures.contains(nameUpper)) {
            wad::MapTexture texture = wad->getTexture2().m_textures.at(isLowercase ? name : nameUpper);
            width = texture.m_width;
            height = texture.m_height;
            data = getTextureAsIndices(*wad, texture);
            foundName = isLowercase ? name : nameUpper;

            break;
        } else if ((isLowercase = wad->getPatches().contains(name), isLowercase) ||
                   wad->getPatches().contains(nameUpper)) {
            wad::Patch patch = wad->getPatches().at(isLowercase ? name : nameUpper);
            width = patch.m_width;
            height = patch.m_height;
            data = wad->getPatchAsIndices(patch);
            foundName = isLowercase ? name : nameUpper;

            break;
        } else if ((isLowercase = wad->getFlats().contains(name), isLowercase) || wad->getFlats().contains(nameUpper)) {
            wad::Flat flat = wad->getFlats().at(isLowercase ? name : nameUpper);
            width = 64;
            height = 64;
            data = wad->getFlatAsIndices(flat);
            foundName = isLowercase ? name : nameUpper;

            break;
        }
    }

    if(outWidth) *outWidth = width;
    if(outHeight) *outHeight = height;
    if(outName) *outName = foundName;
    return data;
}

void WadManager::clear() {
    m_cachedTextures.clear();
    m_cachedSprites.clear();
    m_switchList.clear();
    m_colormapTexture = nullptr;
    m_palettesTexture = nullptr;

    if (m_iwad)
        m_iwad.reset();
    if (m_pwads.size() > 0)
        m_pwads.clear();
}

std::array<wad::Switch, 41> defaultSwitchlist{
    wad::Switch{"SW1BRCOM", "SW2BRCOM", 1},
    {"SW1BRN1", "SW2BRN1", 1},
    {"SW1BRN2", "SW2BRN2", 1},
    {"SW1BRNGN", "SW2BRNGN", 1},
    {"SW1BROWN", "SW2BROWN", 1},
    {"SW1COMM", "SW2COMM", 1},
    {"SW1COMP", "SW2COMP", 1},
    {"SW1DIRT", "SW2DIRT", 1},
    {"SW1EXIT", "SW2EXIT", 1},
    {"SW1GRAY", "SW2GRAY", 1},
    {"SW1GRAY1", "SW2GRAY1", 1},
    {"SW1METAL", "SW2METAL", 1},
    {"SW1PIPE", "SW2PIPE", 1},
    {"SW1SLAD", "SW2SLAD", 1},
    {"SW1STARG", "SW2STARG", 1},
    {"SW1STON1", "SW2STON1", 1},
    {"SW1STON2", "SW2STON2", 1},
    {"SW1STONE", "SW2STONE", 1},
    {"SW1STRTN", "SW2STRTN", 1},
    {"SW1BLUE", "SW2BLUE", 2},
    {"SW1CMT", "SW2CMT", 2},
    {"SW1GARG", "SW2GARG", 2},
    {"SW1GSTON", "SW2GSTON", 2},
    {"SW1HOT", "SW2HOT", 2},
    {"SW1LION", "SW2LION", 2},
    {"SW1SATYR", "SW2SATYR", 2},
    {"SW1SKIN", "SW2SKIN", 2},
    {"SW1VINE", "SW2VINE", 2},
    {"SW1WOOD", "SW2WOOD", 2},
    {"SW1PANEL", "SW2PANEL", 3},
    {"SW1ROCK", "SW2ROCK", 3},
    {"SW1MET2", "SW2MET2", 3},
    {"SW1WDMET", "SW2WDMET", 3},
    {"SW1BRIK", "SW2BRIK", 3},
    {"SW1MOD1", "SW2MOD1", 3},
    {"SW1ZIM", "SW2ZIM", 3},
    {"SW1STON6", "SW2STON6", 3},
    {"SW1TEK", "SW2TEK", 3},
    {"SW1MARB", "SW2MARB", 3},
    {"SW1SKULL", "SW2SKULL", 3},
    {"", "", 0},
};

const std::vector<wad::Switch>& WadManager::getSwitchList() {
    if (!m_switchList.empty())
        return m_switchList;

    std::vector<wad::Wad*> wads;
    wads.push_back(&m_iwad.value());

    for (auto& wad : m_pwads)
        wads.push_back(&wad);

    std::reverse(wads.begin(), wads.end());
    for (auto& wad : wads) {
        for (auto& sw : wad->getSwitches()) {
            m_switchList.push_back(sw);
        }
    }

    if (m_switchList.empty())
        m_switchList.insert(m_switchList.begin(), defaultSwitchlist.begin(), defaultSwitchlist.end());

    return m_switchList;
}

uint64_t WadManager::getWadHash() const {
    uint64_t seed = 0;
    if (m_iwad) {
        nvrhi::hash_combine(seed, m_iwad->getPath());
    }
    for (auto& wad : m_pwads) {
        nvrhi::hash_combine(seed, wad.getPath());
    }
    return seed;
}

std::vector<unsigned char>
WadManager::getTextureAsPixels(wad::Wad& source, wad::MapTexture& texture, const wad::Playpal& palette) {
    const int channels = 4;

    std::vector<unsigned char> pixels;
    pixels.resize(texture.m_width * texture.m_height * channels, 0);

    std::vector<wad::Wad*> wads;
    wads.push_back(&m_iwad.value());

    for (auto& wad : m_pwads)
        wads.push_back(&wad);

    std::reverse(wads.begin(), wads.end());

    for (wad::MapPatch& mappatch : texture.m_patches) {
        const std::string& patchName = source.getPatchNames().m_patches.at(mappatch.m_patchIndex);
        for (auto& wad : wads) {
            std::string nameUpper = patchName;
            std::transform(patchName.begin(), patchName.end(), nameUpper.begin(), ::toupper);

            bool upper = false;
            if (!wad->getPatches().contains(patchName)) {
                if (wad->getPatches().contains(nameUpper))
                    upper = true;
                else
                    continue;
            }

            const wad::Patch& patch = wad->getPatches().at(upper ? nameUpper : patchName);
            std::vector<unsigned char> patchPixels = wad->getPatchAsPixels(patch, palette);

            for (int x = 0; x < patch.m_width; x++) {
                for (int y = 0; y < patch.m_height; y++) {
                    int pixelX = mappatch.m_xOrigin + x;
                    int pixelY = mappatch.m_yOrigin + y;

                    if (pixelX < 0 || pixelX >= texture.m_width || pixelY < 0 || pixelY >= texture.m_height)
                        continue;

                    int textureIndex = (pixelY * texture.m_width + pixelX) * channels;

                    int flippedY = patch.m_height - 1 - y;
                    int patchIndex = (flippedY * patch.m_width + x) * channels;

                    pixels[textureIndex] = patchPixels.at(patchIndex);
                    pixels[textureIndex + 1] = patchPixels.at(patchIndex + 1);
                    pixels[textureIndex + 2] = patchPixels.at(patchIndex + 2);
                    pixels[textureIndex + 3] = patchPixels.at(patchIndex + 3);
                }
            }
        }
    }

    return pixels;
}

std::vector<uint16_t> WadManager::getTextureAsIndices(wad::Wad& source, wad::MapTexture& texture) {
    std::vector<uint16_t> pixels;
    pixels.resize(texture.m_width * texture.m_height);

    std::vector<wad::Wad*> wads;
    wads.push_back(&m_iwad.value());

    for (auto& wad : m_pwads)
        wads.push_back(&wad);

    std::reverse(wads.begin(), wads.end());

    for (wad::MapPatch& mappatch : texture.m_patches) {
        const std::string& patchName = source.getPatchNames().m_patches.at(mappatch.m_patchIndex);
        for (auto& wad : wads) {
            std::string nameUpper = patchName;
            std::transform(patchName.begin(), patchName.end(), nameUpper.begin(), ::toupper);

            bool upper = false;
            if (!wad->getPatches().contains(patchName)) {
                if (wad->getPatches().contains(nameUpper))
                    upper = true;
                else
                    continue;
            }

            const wad::Patch& patch = wad->getPatches().at(upper ? nameUpper : patchName);
            std::vector<uint16_t> patchPixels = wad->getPatchAsIndices(patch);

            for (int x = 0; x < patch.m_width; x++) {
                for (int y = 0; y < patch.m_height; y++) {
                    int pixelX = mappatch.m_xOrigin + x;
                    int pixelY = mappatch.m_yOrigin + y;

                    if (pixelX < 0 || pixelX >= texture.m_width || pixelY < 0 || pixelY >= texture.m_height)
                        continue;

                    int textureIndex = (pixelY * texture.m_width + pixelX);

                    int flippedY = patch.m_height - 1 - y;
                    int patchIndex = (flippedY * patch.m_width + x);

                    pixels[textureIndex] = patchPixels.at(patchIndex);
                }
            }
        }
    }

    return pixels;
}

std::shared_ptr<Texture> WadManager::getPalettesTexture() {
    if (m_palettesTexture)
        return m_palettesTexture;
    std::vector<wad::Wad*> wads;
    wads.push_back(&m_iwad.value());
    for (auto& wad : m_pwads)
        wads.push_back(&wad);
    std::reverse(wads.begin(), wads.end());
    const wad::Wad* selected = nullptr;
    for (wad::Wad* wad : wads) {
        if (wad->getPalettes().size() > 0) {
            selected = wad;
            break;
        }
    }
    if (!selected)
        return nullptr;

    std::vector<uint8_t> pixels;
    pixels.reserve(256 * selected->getPalettes().size() * 4);
    for (auto& palette : selected->getPalettes()) {
        for (auto& color : palette.m_color) {
            pixels.push_back(color.m_red);
            pixels.push_back(color.m_green);
            pixels.push_back(color.m_blue);
            pixels.push_back(255);
        }
    }

    m_palettesTexture = App::get()->getAssetManager()->getTexture(
        pixels, 256, selected->getPalettes().size(), nvrhi::Format::RGBA8_UNORM, 4);

    return m_palettesTexture;
}

std::shared_ptr<Texture> WadManager::getColormapTexture() {
    if (m_colormapTexture)
        return m_colormapTexture;
    std::vector<wad::Wad*> wads;
    wads.push_back(&m_iwad.value());
    for (auto& wad : m_pwads)
        wads.push_back(&wad);
    std::reverse(wads.begin(), wads.end());
    const wad::Wad* selected = nullptr;
    for (wad::Wad* wad : wads) {
        if (wad->getColormaps().size() > 0) {
            selected = wad;
            break;
        }
    }
    if (!selected)
        return nullptr;

    std::vector<uint8_t> pixels;
    pixels.reserve(256 * selected->getColormaps().size());
    for (auto& map : selected->getColormaps()) {
        pixels.insert(pixels.end(), map.m_indices.begin(), map.m_indices.end());
    }

    m_colormapTexture = App::get()->getAssetManager()->getTexture(
        pixels, 256, selected->getColormaps().size(), nvrhi::Format::R8_UINT, 1);

    return m_colormapTexture;
}
