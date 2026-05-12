#include "wad_manager.hpp"
#include "engine/core/app.hpp"

#include <algorithm>
#include <filesystem>
#include <string>

void WadManager::loadIWAD(const std::string& path) {
    if(!std::filesystem::exists(path)) return;
    m_iwad = wad::Wad(path);
    m_cachedSprites.clear();
}

void WadManager::loadPWAD(const std::string& path) {
    if(!std::filesystem::exists(path)) return;
    m_pwads.emplace_back(path);
    m_cachedSprites.clear();
}

bool WadManager::hasMaps() {
    if(m_iwad && m_iwad->getMaps().size() > 0) return true;

    for(auto& wad : m_pwads) {
        if(wad.getMaps().size() > 0) return true;
    }

    return false;
}

const wad::Map* WadManager::getMap(int idx) {
    assert(m_iwad);

    if(m_pwads.size() > 0 && m_pwads.back().getMaps().size() > idx)
        return &m_pwads.back().getMaps().at(idx);

    if(m_iwad->getMaps().size() > idx)
        return &m_iwad->getMaps().at(idx);

    return nullptr;
}

const std::vector<wad::Map>& WadManager::getMaps() {
    if(m_pwads.size() > 0) return m_pwads.back().getMaps();
    return m_iwad->getMaps();
}

const std::vector<SpriteEntry>& WadManager::getSprites() {
    if(!m_cachedSprites.empty()) return m_cachedSprites;

    std::vector<wad::Wad*> wads;
    wads.push_back(&m_iwad.value());

    for(auto& wad : m_pwads)
        wads.push_back(&wad);

    std::reverse(wads.begin(), wads.end());

    const wad::Playpal* palette;

    for(wad::Wad* wad : wads) {
        if(wad->getPalettes().size() > 0) {
            palette = &wad->getPalettes().at(0);
            break;
        }
    }

    for(wad::Wad* wad : wads) {
        for(auto& sprite : wad->getSprites()) {
            std::vector<unsigned char> pixels = wad->getPatchAsPixels(*sprite.second, *palette);
            auto texture = App::get()->getAssetManager()->getTexture(pixels, sprite.second->m_width, sprite.second->m_height);
            m_cachedSprites.push_back(SpriteEntry{
                sprite.first,
                sprite.second,
                texture
            });
        }
    }
    return m_cachedSprites;
}

LumpTexture WadManager::getTexture(const std::string& name) {
    assert(m_iwad);

    if(m_cachedTextures.count(name) > 0)
        return m_cachedTextures.at(name);

    std::vector<unsigned char> data;
    wad::LumpEntry* lump = nullptr;
	int width = -1;
	int height = -1;

	std::string nameUpper = name;

	std::transform(name.begin(), name.end(), nameUpper.begin(), ::toupper);

    std::vector<wad::Wad*> wads;
    wads.push_back(&m_iwad.value());

    for(auto& wad : m_pwads)
        wads.push_back(&wad);

    std::reverse(wads.begin(), wads.end());

    const wad::Playpal* palette;

    for(wad::Wad* wad : wads) {
        if(wad->getPalettes().size() > 0) {
            palette = &wad->getPalettes().at(0);
            break;
        }
    }

    std::reverse(wads.begin(), wads.end());

    for(wad::Wad* wad : wads) {
        bool isLowercase = false;

        if ((isLowercase = wad->getTexture1().m_textures.contains(name), isLowercase) || wad->getTexture1().m_textures.contains(nameUpper)) {
            wad::MapTexture texture = wad->getTexture1().m_textures.at(isLowercase ? name : nameUpper);
            width = texture.m_width;
            height = texture.m_height;
            data = wad->getTextureAsPixels(texture, *palette);
            lump = wad->getLump(name);

            break;
        }
        else if ((isLowercase = wad->getTexture2().m_textures.contains(name), isLowercase) || wad->getTexture2().m_textures.contains(nameUpper)) {
            wad::MapTexture texture = wad->getTexture2().m_textures.at(isLowercase ? name : nameUpper);
            width = texture.m_width;
            height = texture.m_height;
            data = wad->getTextureAsPixels(texture, *palette);
            lump = wad->getLump(name);

            break;
        }
        else if((isLowercase = wad->getPatches().contains(name), isLowercase) || wad->getPatches().contains(nameUpper)) {
            wad::Patch patch = wad->getPatches().at(isLowercase ? name : nameUpper);
            width = patch.m_width;
            height = patch.m_height;
            data = wad->getPatchAsPixels(patch, *palette);
            lump = wad->getLump(name);

            break;
        }
        else if((isLowercase = wad->getFlats().contains(name), isLowercase) || wad->getFlats().contains(nameUpper)) {
            wad::Flat flat = wad->getFlats().at(isLowercase ? name : nameUpper);
            width = 64;
            height = 64;
            data = wad->getFlatAsPixels(flat, *palette);
            lump = wad->getLump(name);

            break;
        }
    }

    auto texture = App::get()->getAssetManager()->getTexture(data, width, height);
    LumpTexture entry = {lump, texture};
    m_cachedTextures.insert({ name, entry });

    return entry;
}

void WadManager::clear() {
    m_cachedTextures.clear();

    if(m_iwad)
        m_iwad.reset();
    if(m_pwads.size() > 0)
        m_pwads.clear();
}