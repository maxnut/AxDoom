#include "wad_manager.hpp"
#include "engine/core/app.hpp"
#include "nvrhi/nvrhi.h"

#include <algorithm>
#include <filesystem>
#include <stdexcept>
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
    m_textureTable = nullptr;
    m_spriteTable = nullptr;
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
    m_textureTable = nullptr;
    m_spriteTable = nullptr;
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

    if(!m_textureTable) getTextureTable();
    size_t index = m_cachedTextures.size();

    if(index > UINT16_MAX) {
        throw std::runtime_error("Too many textures!");
    }

    auto texture =
        App::get()->getAssetManager()->getTexture((uint8_t*)data.data(), width, height, nvrhi::Format::R16_UINT, 2);
    LumpTexture entry = {outname, texture, (uint16_t)index};
    m_cachedTextures.insert({name, entry});

    nvrhi::BindingSetItem item = nvrhi::BindingSetItem::Texture_SRV(index, texture->getHandle());
    App::get()->getDeviceManager()->getDevice()->writeDescriptorTable(m_textureTable, item);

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
    m_textureTable = nullptr;
    m_spriteTable = nullptr;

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

                    int patchIndex = (y * patch.m_width + x);

                    uint16_t pixel = patchPixels.at(patchIndex);
                    if(pixel & 0x100)
                        pixels[textureIndex] = pixel;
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

nvrhi::DescriptorTableHandle WadManager::getSpriteTable() {
    if(m_spriteTable) return m_spriteTable;

    auto device = App::get()->getDeviceManager()->getDevice();
    auto& sprites = getSprites();

    nvrhi::BindlessLayoutDesc bindlessDesc;
    bindlessDesc.setVisibility(nvrhi::ShaderType::All);
    bindlessDesc.setMaxCapacity(sprites.size());
    bindlessDesc.addRegisterSpace(nvrhi::BindingLayoutItem::Texture_SRV(0));
    auto bindlessLayout = device->createBindlessLayout(bindlessDesc);
    m_spriteTable = device->createDescriptorTable(bindlessLayout);

    for (size_t i = 0; i < sprites.size(); i++) {
        nvrhi::BindingSetItem item = nvrhi::BindingSetItem::Texture_SRV(i, sprites[i].m_texture->getHandle());
        device->writeDescriptorTable(m_spriteTable, item);
    }

    return m_spriteTable;
}

nvrhi::DescriptorTableHandle WadManager::getTextureTable() {
    if(m_textureTable) return m_textureTable;
    auto device = App::get()->getDeviceManager()->getDevice();

    size_t maxCapacity = m_iwad->getTexture1().m_textures.size() + m_iwad->getTexture2().m_textures.size();
    maxCapacity += m_iwad->getFlats().size();
    for(auto& pwad : m_pwads) {
        maxCapacity += pwad.getTexture1().m_textures.size() + pwad.getTexture2().m_textures.size();
        maxCapacity += pwad.getFlats().size();
    }

    nvrhi::BindlessLayoutDesc bindlessDesc;
    bindlessDesc.setVisibility(nvrhi::ShaderType::All);
    bindlessDesc.setMaxCapacity(maxCapacity);
    bindlessDesc.addRegisterSpace(nvrhi::BindingLayoutItem::Texture_SRV(0));
    auto bindlessLayout = device->createBindlessLayout(bindlessDesc);
    m_textureTable = device->createDescriptorTable(bindlessLayout);

    return m_textureTable;
}

