#include "wad_manager.hpp"
#include "doom/defs.hpp"
#include "doom/game.hpp"
#include "doom/type.hpp"
#include "app.hpp"
#include "shaders.hpp"
#include "utils.hpp"
#include "wad/types.hpp"
#include "wm_types.hpp"

#include <iterator>
#include <ranges>

WadManager* WadManager::s_instance = nullptr;

WadManager::WadManager() {
    assert(!s_instance);
    s_instance = this;
}

WadManager::~WadManager() {
    assert(s_instance);
    clear();
    s_instance = nullptr;
}

void WadManager::loadIWAD(const std::string& path) {
    if (!std::filesystem::exists(path)) return;
    m_iwad.emplace(path);

    clearInternal();
}

void WadManager::loadPWAD(const std::string& path) {
    if (!std::filesystem::exists(path)) return;
    m_pwads.emplace_back(path);

    clearInternal();
}

bool WadManager::hasMaps() {
    if (m_iwad && m_iwad->getMaps().size() > 0) return true;

    for (auto& wad : m_pwads) {
        if (wad.getMaps().size() > 0) return true;
    }

    return false;
}

std::vector<wad::Map*>& WadManager::getMaps() {
    if (!m_mapList.empty()) return m_mapList;

    for (wad::Wad* wad : getWadList()) {
        for (auto& map : wad->getMaps()) {
            m_mapList.push_back(&map);
        }
    }

    return m_mapList;
}

void WadManager::loadMap(wad::Map& map) {
    for (wad::Wad* wad : getWadList()) {
        for (auto& map2 : wad->getMaps()) {
            if (&map == &map2) wad->loadMap(map);
        }
    }
}

const std::vector<SpriteEntry>& WadManager::getSprites() {
    if (!m_cachedSprites.empty()) return m_cachedSprites;

    ankerl::unordered_dense::map<std::string, SpriteEntry> sprites;
    for (auto it = getWadList().rbegin(); it != getWadList().rend(); it++) {
        wad::Wad* wad = *it;
        for (auto& sprite : wad->getSprites()) {
            std::vector<uint16_t> indices = wad->getPatchAsIndices(*sprite.second);
            auto texture = App::get()->getAssetManager()->getTexture(
                (uint8_t*)indices.data(), sprite.second->m_width, sprite.second->m_height, nvrhi::Format::R16_UINT);
            sprites[sprite.first->m_name] = SpriteEntry{sprite.first, sprite.second, texture};
        }
    }

    static wad::LumpEntry s_tntEntry;
    static wad::Patch s_tntPatch;
    s_tntEntry.m_name = "TNT1A0";
    std::vector<uint16_t> indices = {0x00};
    auto texture = App::get()->getAssetManager()->getTexture((uint8_t*)indices.data(), 1, 1, nvrhi::Format::R16_UINT);
    sprites["TNT1"] = {&s_tntEntry, &s_tntPatch, texture};

    m_cachedSprites.resize(sprites.size());
    std::transform(sprites.values().begin(), sprites.values().end(), m_cachedSprites.begin(), [&](auto& pair) {
        return pair.second;
    });

    return m_cachedSprites;
}

LumpTexture WadManager::getWallTexture(const std::string& name) {
    return getTextureInternal(name,
                              "WALL_" + name,
                              LumpTexture::Wall,
                              [&](const std::string& name,
                                  size_t& outWidth,
                                  size_t& outHeight,
                                  std::string& outName,
                                  const wad::Patch*& outPatch) {
                                  return getWallTextureAsIndices(name, &outWidth, &outHeight, &outName, &outPatch);
                              });
}

LumpTexture WadManager::getFlatTexture(const std::string& name) {
    return getTextureInternal(name,
                              "FLAT_" + name,
                              LumpTexture::Flat,
                              [&](const std::string& name,
                                  size_t& outWidth,
                                  size_t& outHeight,
                                  std::string& outName,
                                  const wad::Patch*& outPatch) {
                                  outPatch = nullptr;
                                  return getFlatAsIndices(name, &outWidth, &outHeight, &outName);
                              });
}

LumpTexture WadManager::getPatchTexture(const std::string& name) {
    return getTextureInternal(name,
                              "PATCH_" + name,
                              LumpTexture::Patch,
                              [&](const std::string& name,
                                  size_t& outWidth,
                                  size_t& outHeight,
                                  std::string& outName,
                                  const wad::Patch*& outPatch) {
                                  return getPatchAsIndices(name, outPatch, &outWidth, &outHeight, &outName);
                              });
}

LumpTexture WadManager::getTextureInternal(
    const std::string& name,
    const std::string& cacheName,
    LumpTexture::Source source,
    std::function<std::vector<uint16_t>(const std::string&, size_t&, size_t&, std::string&, const wad::Patch*&)>
        provider) {
    assert(m_iwad);

    if (m_cachedTextures.count(cacheName) > 0) return m_cachedTextures.at(cacheName);

    size_t width, height;
    std::string outname;
    const wad::Patch* outpatch;
    std::vector<uint16_t> data = provider(name, width, height, outname, outpatch);

    if (data.empty()) return {};

    size_t index = m_cachedTextures.size();

    if (index > UINT16_MAX) {
        utils::abort("WadManager::getTexture: Too many textures!");
    }

    auto texture =
        App::get()->getAssetManager()->getTexture((uint8_t*)data.data(), width, height, nvrhi::Format::R16_UINT);
    LumpTexture entry = {source, outname, texture, outpatch, (uint16_t)index};
    m_cachedTextures.insert({cacheName, entry});

    nvrhi::BindingSetItem item = nvrhi::BindingSetItem::Texture_SRV(index, texture->getHandle());
    if (!App::get()->getDeviceManager()->getDevice()->writeDescriptorTable(getTextureTable(), item)) {
        utils::abort("WadManager::getTexture: Failed to write texture to table");
    }

    TextureInfo info(width, height);
    Buffer infoBuf = getTextureInfo();
    infoBuf.write(
        App::get()->getDeviceManager()->getCommandList(), &info, sizeof(TextureInfo), index * sizeof(TextureInfo));

    return entry;
}

std::vector<uint16_t> WadManager::getWallTextureAsIndices(
    const std::string& name, size_t* outWidth, size_t* outHeight, std::string* outName, const wad::Patch** outPatch) {
    assert(m_iwad);

    std::vector<uint16_t> data;
    std::string foundName;
    const wad::Patch* foundPatch = nullptr;
    size_t width = 0;
    size_t height = 0;

    std::string nameUpper = name;

    std::transform(name.begin(), name.end(), nameUpper.begin(), ::toupper);

    for (wad::Wad* wad : getWadList()) {
        bool isLowercase = false;

        if ((isLowercase = wad->getTexture1().m_textures.contains(name), isLowercase) ||
            wad->getTexture1().m_textures.contains(nameUpper)) {
            wad::MapTexture texture = wad->getTexture1().m_textures.at(isLowercase ? name : nameUpper);
            width = texture.m_width;
            height = texture.m_height;
            data = getMapTextureAsIndices(*wad, texture);
            foundName = isLowercase ? name : nameUpper;

            break;
        } else if ((isLowercase = wad->getTexture2().m_textures.contains(name), isLowercase) ||
                   wad->getTexture2().m_textures.contains(nameUpper)) {
            wad::MapTexture texture = wad->getTexture2().m_textures.at(isLowercase ? name : nameUpper);
            width = texture.m_width;
            height = texture.m_height;
            data = getMapTextureAsIndices(*wad, texture);
            foundName = isLowercase ? name : nameUpper;

            break;
        } else if ((isLowercase = wad->getPatches().contains(name), isLowercase) ||
                   wad->getPatches().contains(nameUpper)) {
            const wad::Patch& patch = wad->getPatches().at(isLowercase ? name : nameUpper);
            width = patch.m_width;
            height = patch.m_height;
            data = wad->getPatchAsIndices(patch);
            foundName = isLowercase ? name : nameUpper;
            foundPatch = &patch;

            break;
        }
    }

    if (outWidth) *outWidth = width;
    if (outHeight) *outHeight = height;
    if (outName) *outName = foundName;
    if (outPatch) {
        *outPatch = foundPatch;
    }
    return data;
}

std::vector<uint16_t> WadManager::getPatchAsIndices(
    const std::string& name, const wad::Patch*& outPatch, size_t* outWidth, size_t* outHeight, std::string* outName) {
    assert(m_iwad);

    std::vector<uint16_t> data;
    std::string foundName;
    const wad::Patch* foundPatch = nullptr;
    size_t width = 0;
    size_t height = 0;

    std::string nameUpper = name;

    std::transform(name.begin(), name.end(), nameUpper.begin(), ::toupper);

    for (wad::Wad* wad : getWadList()) {
        bool isLowercase = false;

        if ((isLowercase = wad->getPatches().contains(name), isLowercase) || wad->getPatches().contains(nameUpper)) {
            const wad::Patch& patch = wad->getPatches().at(isLowercase ? name : nameUpper);
            width = patch.m_width;
            height = patch.m_height;
            data = wad->getPatchAsIndices(patch);
            foundName = isLowercase ? name : nameUpper;
            foundPatch = &patch;

            break;
        }
    }

    if (outWidth) *outWidth = width;
    if (outHeight) *outHeight = height;
    if (outName) *outName = foundName;
    outPatch = foundPatch;
    return data;
}

std::vector<uint16_t>
WadManager::getFlatAsIndices(const std::string& name, size_t* outWidth, size_t* outHeight, std::string* outName) {
    assert(m_iwad);

    std::vector<uint16_t> data;
    std::string foundName;
    const wad::Patch* foundPatch = nullptr;
    size_t width = 0;
    size_t height = 0;

    std::string nameUpper = name;

    std::transform(name.begin(), name.end(), nameUpper.begin(), ::toupper);

    for (wad::Wad* wad : getWadList()) {
        bool isLowercase = false;

        if ((isLowercase = wad->getFlats().contains(name), isLowercase) || wad->getFlats().contains(nameUpper)) {
            wad::Flat flat = wad->getFlats().at(isLowercase ? name : nameUpper);
            width = 64;
            height = 64;
            data = wad->getFlatAsIndices(flat);
            foundName = isLowercase ? name : nameUpper;

            break;
        }
    }

    if (outWidth) *outWidth = width;
    if (outHeight) *outHeight = height;
    if (outName) *outName = foundName;
    return data;
}

void WadManager::clear() {
    clearInternal();
    if (m_iwad) m_iwad.reset();
    if (m_pwads.size() > 0) m_pwads.clear();
    m_gameMode = doom::indetermined;
}

void WadManager::clearInternal() {
    m_cachedTextures.clear();
    m_cachedSprites.clear();
    m_switchList.clear();
    m_wadList.clear();
    m_cachedAnimations.clear();
    m_mapList.clear();
    for (auto& sound : m_cachedSounds) {
        UnloadSound(sound.second.m_sound);
    }
    m_cachedSounds.clear();
    m_colormapTexture = nullptr;
    m_palettesTexture = nullptr;
    m_fuzzyTexture = nullptr;
    m_textureTable = nullptr;
    m_spriteTable = nullptr;
    m_wadPreferences.reset();
    m_spriteGPUData = {};
    m_textureInfo = {};

    m_gameMode = doom::indetermined;
    m_mission = doom::Mission::none;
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

std::array<wad::AnimDef, 22> s_defaultAnimList{
    wad::AnimDef{0, "NUKAGE3", "NUKAGE1", 8},   wad::AnimDef{0, "FWATER4", "FWATER1", 8},
    wad::AnimDef{0, "SWATER4", "SWATER1", 8},   wad::AnimDef{0, "LAVA4", "LAVA1", 8},
    wad::AnimDef{0, "BLOOD3", "BLOOD1", 8},     wad::AnimDef{0, "RROCK08", "RROCK05", 8},
    wad::AnimDef{0, "SLIME04", "SLIME01", 8},   wad::AnimDef{0, "SLIME08", "SLIME05", 8},
    wad::AnimDef{0, "SLIME12", "SLIME09", 8},   wad::AnimDef{1, "BLODGR4", "BLODGR1", 8},
    wad::AnimDef{1, "SLADRIP3", "SLADRIP1", 8}, wad::AnimDef{1, "BLODRIP4", "BLODRIP1", 8},
    wad::AnimDef{1, "FIREWALL", "FIREWALA", 8}, wad::AnimDef{1, "GSTFONT3", "GSTFONT1", 8},
    wad::AnimDef{1, "FIRELAVA", "FIRELAV3", 8}, wad::AnimDef{1, "FIREMAG3", "FIREMAG1", 8},
    wad::AnimDef{1, "FIREBLU2", "FIREBLU1", 8}, wad::AnimDef{1, "ROCKRED3", "ROCKRED1", 8},
    wad::AnimDef{1, "BFALL4", "BFALL1", 8},     wad::AnimDef{1, "SFALL4", "SFALL1", 8},
    wad::AnimDef{1, "WFALL4", "WFALL1", 8},     wad::AnimDef{1, "DBRAIN4", "DBRAIN1", 8},
};

const std::vector<wad::Switch>& WadManager::getSwitchList() {
    if (!m_switchList.empty()) return m_switchList;

    for (auto& wad : getWadList()) {
        for (auto& sw : wad->getSwitches()) {
            m_switchList.push_back(sw);
        }
    }

    if (m_switchList.empty())
        m_switchList.insert(m_switchList.begin(), defaultSwitchlist.begin(), defaultSwitchlist.end());

    return m_switchList;
}

std::vector<uint16_t> WadManager::getMapTextureAsIndices(wad::Wad& source, wad::MapTexture& texture) {
    std::vector<uint16_t> pixels;
    pixels.resize(texture.m_width * texture.m_height);

    for (wad::MapPatch& mappatch : texture.m_patches) {
        const std::string& patchName = source.getPatchNames().m_patches.at(mappatch.m_patchIndex);
        for (auto& wad : getWadList()) {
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

                    if (pixelX < 0 || pixelX >= texture.m_width || pixelY < 0 || pixelY >= texture.m_height) continue;

                    int textureIndex = (pixelY * texture.m_width + pixelX);

                    int patchIndex = (y * patch.m_width + x);

                    uint16_t pixel = patchPixels.at(patchIndex);
                    if (pixel & 0x100) pixels[textureIndex] = pixel;
                }
            }

            break;
        }
    }

    return pixels;
}

std::shared_ptr<Texture> WadManager::getPalettesTexture() {
    if (m_palettesTexture) return m_palettesTexture;

    const wad::Wad* selected = nullptr;
    for (wad::Wad* wad : getWadList()) {
        if (wad->getPalettes().size() > 0) {
            selected = wad;
            break;
        }
    }
    if (!selected) return nullptr;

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
        pixels, 256, selected->getPalettes().size(), nvrhi::Format::RGBA8_UNORM);

    return m_palettesTexture;
}

glm::vec3 WadManager::getPaletteColor(uint8_t index) {
    for (wad::Wad* wad : getWadList()) {
        if (wad->getPalettes().empty()) continue;

        const wad::Color& c = wad->getPalettes().front().m_color[index];
        return glm::vec3(c.m_red, c.m_green, c.m_blue) / 255.0f;
    }

    return glm::vec3(0.0f);
}

std::shared_ptr<Texture> WadManager::getColormapTexture() {
    if (m_colormapTexture) return m_colormapTexture;

    const wad::Wad* selected = nullptr;
    for (wad::Wad* wad : getWadList()) {
        if (wad->getColormaps().size() > 0) {
            selected = wad;
            break;
        }
    }
    if (!selected) return nullptr;

    std::vector<uint8_t> pixels;
    pixels.reserve(256 * selected->getColormaps().size());
    for (auto& map : selected->getColormaps()) {
        pixels.insert(pixels.end(), map.m_indices.begin(), map.m_indices.end());
    }

    m_colormapTexture =
        App::get()->getAssetManager()->getTexture(pixels, 256, selected->getColormaps().size(), nvrhi::Format::R8_UINT);

    return m_colormapTexture;
}

nvrhi::DescriptorTableHandle WadManager::getSpriteTable() {
    if (m_spriteTable) return m_spriteTable;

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
    if (m_textureTable) return m_textureTable;
    auto device = App::get()->getDeviceManager()->getDevice();

    size_t maxCapacity =
        m_iwad->getTexture1().m_textures.size() + m_iwad->getTexture2().m_textures.size() + m_iwad->getPatches().size();
    maxCapacity += m_iwad->getFlats().size();
    for (auto& pwad : m_pwads) {
        maxCapacity += pwad.getTexture1().m_textures.size() + pwad.getTexture2().m_textures.size();
        maxCapacity += pwad.getFlats().size() + pwad.getPatches().size();
    }

    nvrhi::BindlessLayoutDesc bindlessDesc;
    bindlessDesc.setVisibility(nvrhi::ShaderType::All);
    bindlessDesc.setMaxCapacity(maxCapacity);
    bindlessDesc.addRegisterSpace(nvrhi::BindingLayoutItem::Texture_SRV(0));
    auto bindlessLayout = device->createBindlessLayout(bindlessDesc);
    m_textureTable = device->createDescriptorTable(bindlessLayout);

    return m_textureTable;
}

Buffer WadManager::getTextureInfo() {
    if (m_textureInfo.getHandle()) return m_textureInfo;
    size_t maxCapacity =
        m_iwad->getTexture1().m_textures.size() + m_iwad->getTexture2().m_textures.size() + m_iwad->getPatches().size();
    maxCapacity += m_iwad->getFlats().size();
    for (auto& pwad : m_pwads) {
        maxCapacity += pwad.getTexture1().m_textures.size() + pwad.getTexture2().m_textures.size();
        maxCapacity += pwad.getFlats().size() + pwad.getPatches().size();
    }
    m_textureInfo = utils::getStructuredBuffer<TextureInfo>(App::get()->getDeviceManager(), maxCapacity);
    return m_textureInfo;
}

std::vector<AnimationEntry>& WadManager::getAnimationList() {
    if (!m_cachedAnimations.empty()) {
        return m_cachedAnimations;
    }

    std::vector<const wad::MapTexture*> allTextures;
    std::vector<std::pair<std::string, const wad::Flat*>> allFlats;
    std::vector<wad::AnimDef> animations;

    {
        size_t ntextures = 0, nflats = 0, nanimations = 0;
        for (wad::Wad* wad : getWadList()) {
            ntextures += wad->getTexture1().m_textures.size();
            ntextures += wad->getTexture2().m_textures.size();
            nflats += wad->getFlats().size();
            nanimations += wad->getAnimations().size();
        }
        allTextures.reserve(ntextures);
        allFlats.reserve(nflats);
        animations.reserve(nanimations == 0 ? s_defaultAnimList.size() : nanimations);
    }

    for (auto it = getWadList().rbegin(); it != getWadList().rend(); it++) {
        const wad::Wad* wad = *it;
        for (auto& pair : wad->getTexture1().m_textures) {
            allTextures.push_back(&pair.second);
        }
        for (auto& pair : wad->getTexture2().m_textures) {
            allTextures.push_back(&pair.second);
        }
        for (auto& pair : wad->getFlats()) {
            allFlats.push_back({pair.first, &pair.second});
        }
        animations.insert(animations.begin(), wad->getAnimations().begin(), wad->getAnimations().end());
    }

    if (animations.empty()) {
        animations.insert(animations.begin(), s_defaultAnimList.begin(), s_defaultAnimList.end());
    }

    for (auto& animation : animations) {
        std::optional<AnimationEntry> optAnim = getAnimation(animation, allTextures, allFlats);
        if (!optAnim) continue;
        m_cachedAnimations.push_back(std::move(*optAnim));
    }

    return m_cachedAnimations;
}

template <typename T, typename Pred> std::optional<size_t> findLast(const std::vector<T>& v, Pred cond) {
    auto rit = std::find_if(v.rbegin(), v.rend(), cond);
    if (rit == v.rend()) return std::nullopt;
    return static_cast<size_t>(std::distance(rit, v.rend())) - 1;
}

std::optional<AnimationEntry>
WadManager::getAnimation(const wad::AnimDef& anim,
                         const std::vector<const wad::MapTexture*>& allTextures,
                         const std::vector<std::pair<std::string, const wad::Flat*>>& allFlats) {
    if (anim.m_isTexture) {
        auto first = findLast(allTextures, [&](const wad::MapTexture* e) { return e->m_name == anim.m_startName; });
        auto last = findLast(allTextures, [&](const wad::MapTexture* e) { return e->m_name == anim.m_endName; });
        if (!first || !last) {
            return std::nullopt;
        }

        AnimationEntry entry;
        entry.m_isTexture = true;
        entry.m_speed = anim.m_speed;

        for (size_t i = first.value(); i <= last.value(); i++) {
            entry.m_frames.push_back(getWallTexture(allTextures[i]->m_name));
            entry.m_previousFrames.push_back(entry.m_previousFrames.size());
        }

        return entry;
    }

    auto first = findLast(allFlats, [&](auto& pair) { return pair.first == anim.m_startName; });
    auto last = findLast(allFlats, [&](auto& pair) { return pair.first == anim.m_endName; });
    if (!first || !last) {
        return std::nullopt;
    }

    AnimationEntry entry;
    entry.m_isTexture = false;
    entry.m_speed = anim.m_speed;

    for (size_t i = first.value(); i <= last.value(); i++) {
        entry.m_frames.push_back(getFlatTexture(allFlats[i].first));
        entry.m_previousFrames.push_back(entry.m_previousFrames.size());
    }

    return entry;
}

std::vector<wad::Wad*>& WadManager::getWadList() {
    if (!m_wadList.empty()) {
        return m_wadList;
    }

    if (m_iwad) m_wadList.push_back(&m_iwad.value());
    for (auto& wad : m_pwads) m_wadList.push_back(&wad);
    std::reverse(m_wadList.begin(), m_wadList.end());

    return m_wadList;
}

std::optional<SoundEntry> WadManager::getSound(const std::string& name) {
    if (m_cachedSounds.count(name) > 0) return m_cachedSounds.at(name);

    std::string nameUpper = name;
    std::transform(name.begin(), name.end(), nameUpper.begin(), ::toupper);

    const wad::Sound* sound = nullptr;

    for (wad::Wad* wad : getWadList()) {
        if (wad->getSounds().contains(name)) {
            sound = &wad->getSounds().at(name);
            break;
        } else if (wad->getSounds().contains(nameUpper)) {
            sound = &wad->getSounds().at(nameUpper);
            break;
        }
    }

    if (!sound) {
        return std::nullopt;
    }

    SoundEntry entry(*sound);
    m_cachedSounds.insert({name, entry});
    return entry;
}

SoundEntry::SoundEntry(const wad::Sound& sound) {
    constexpr size_t DMXHDRSIZE = 8;
    constexpr size_t DMXPADSIZE = 16;
    constexpr uint32_t OUTPUT_SAMPLE_RATE = AUDIO_DEVICE_SAMPLE_RATE;

    const uint8_t* src = reinterpret_cast<const uint8_t*>(sound.m_samples.data()) + DMXHDRSIZE + DMXPADSIZE;
    const size_t srcSampleCount = sound.m_sampleCount - DMXPADSIZE * 2;
    const uint32_t srcRate = sound.m_sampleRate;

    if (srcRate == OUTPUT_SAMPLE_RATE) {
        std::vector<int16_t> samples(srcSampleCount);

        for (size_t i = 0; i < srcSampleCount; ++i) {
            samples[i] = (int16_t(src[i]) - 128) << 8;
        }

        Wave wave;
        wave.frameCount = samples.size();
        wave.sampleRate = OUTPUT_SAMPLE_RATE;
        wave.sampleSize = 16;
        wave.channels = 1;
        wave.data = samples.data();

        m_sound = LoadSoundFromWave(wave);
        return;
    }

    // emulate dsda-doom's runtime sound interpolation at load time
    // because i could not figure out at all how to do it using miniaudio resamplers :)
    // and don't want to swap audio library just to use a different resampler that might not even be close
    // this improves doom sfx audio quality by a bit at the cost of some extra memory

    const size_t outputSampleCount = (srcSampleCount * OUTPUT_SAMPLE_RATE + srcRate - 1) / srcRate;

    std::vector<int16_t> samples(outputSampleCount);
    const uint64_t step = (uint64_t(srcRate) << 16) / OUTPUT_SAMPLE_RATE;

    uint64_t position = 0;

    for (size_t i = 0; i < outputSampleCount; ++i) {
        const size_t srcIndex = position >> 16;
        const uint32_t fraction = position & 0xffff;

        const size_t nextIndex = std::min(srcIndex + 1, srcSampleCount - 1);

        const uint32_t s0 = src[srcIndex];
        const uint32_t s1 = src[nextIndex];

        const int32_t interpolated = int32_t(s0) * (65536 - fraction) + int32_t(s1) * fraction - 0x800000;

        samples[i] = int16_t(interpolated >> 8);

        position += step;
    }

    Wave wave;
    wave.frameCount = samples.size();
    wave.sampleRate = OUTPUT_SAMPLE_RATE;
    wave.sampleSize = 16;
    wave.channels = 1;
    wave.data = samples.data();

    m_sound = LoadSoundFromWave(wave);
}

std::vector<char> WadManager::getLumpData(const std::string& name) {
    for (wad::Wad* wad : getWadList()) {
        auto opt = wad->getLump(name);
        if (!opt) continue;
        return wad->getLumpData(*opt);
    }
    return {};
}

size_t WadManager::getLumpSize(const std::string& name) {
    for (wad::Wad* wad : getWadList()) {
        auto opt = wad->getLump(name);
        if (!opt) continue;
        return opt->m_size;
    }
    return 0;
}

doom::GameMode WadManager::getGameMode() {
    if (m_gameMode != doom::indetermined) return m_gameMode;

    size_t ud = 0, rg = 0, sw = 0, cm = 0, sc = 0;

    for (auto& lump : m_iwad->getLumps()) {
        if (lump.m_name[0] == 'E' && lump.m_name[2] == 'M' && lump.m_name.size() == 4) {
            if (lump.m_name[1] == '4')
                ++ud;
            else if (lump.m_name[1] == '3')
                ++rg;
            else if (lump.m_name[1] == '2')
                ++rg;
            else if (lump.m_name[1] == '1')
                ++sw;
        } else if (lump.m_name[0] == 'M' && lump.m_name[1] == 'A' && lump.m_name[2] == 'P' && lump.m_name.size() == 5) {
            ++cm;
            if (lump.m_name[3] == '3') {
                if (lump.m_name[4] == '1' || lump.m_name[4] == '2') {
                    ++sc;
                }
            }
        }
    }

    if (cm >= 30) {
        m_gameMode = doom::commercial;
    } else if (ud >= 9) {
        m_gameMode = doom::retail;
    } else if (rg >= 18) {
        m_gameMode = doom::registered;
    } else if (sw >= 9) {
        m_gameMode = doom::shareware;
    }

    return m_gameMode;
}

doom::Mission WadManager::getMission() {
    using namespace doom;

    if (m_mission != doom::Mission::none) return m_mission;

    for (auto& pwad : m_pwads) {
        std::string name = std::filesystem::path(pwad.getPath()).filename().string();
        if (!utils::icompare(name, "nerve.wad")) {
            m_mission = doom::Mission::pack_nerve;
            return m_mission;
        }
    }

    if (!m_iwad) return m_mission;

    std::string name = std::filesystem::path(m_iwad->getPath()).filename().string();

    switch (getGameMode()) {
    case retail:
    case registered:
    case shareware:
        m_mission = Mission::doom;
        if (!utils::icompare(name, "chex.wad"))
            m_mission = Mission::tc_chex;
        else if (!utils::icompare(name, "chex3v.wad"))
            m_mission = Mission::tc_chex3v;
        else if (!utils::icompare(name, "rekkrsa.wad"))
            m_mission = Mission::tc_rekkr;
        else if (!utils::icompare(name, "freedoom1.wad"))
            m_mission = Mission::tc_freedoom;
        break;
    case commercial:
        m_mission = Mission::doom2;
        /*if (!utils::icompare(name, "doom2f.wad"))
            language = french;
        else */
        if (!utils::icompare(name, "tnt.wad"))
            m_mission = Mission::pack_tnt;
        else if (!utils::icompare(name, "plutonia.wad"))
            m_mission = Mission::pack_plut;
        else if (!utils::icompare(name, "chex3d2.wad"))
            m_mission = Mission::tc_chex3v;
        else if (!utils::icompare(name, "hacx.wad"))
            m_mission = Mission::tc_hacx;
        else if ((!utils::icompare(name, "freedoom2.wad")) || (!utils::icompare(name, "freedm.wad")))
            m_mission = Mission::tc_freedoom;
        break;
    default:
        m_mission = Mission::none;
        break;
    }

    return m_mission;
}

std::optional<doom::CompLevel> WadManager::getWadCompLevel() {
    auto data = getLumpData("COMPLVL");
    if (data.empty()) return std::nullopt;

    std::string_view sv(data.data(), data.size());

    if (sv == "vanilla") {
        if (getGameMode() == doom::commercial)
            return doom::doom2_19_compatibility;
        else
            return doom::ultdoom_compatibility;
    } else if (sv == "boom") {
        return doom::boom_202_compatibility;
    } else if (sv == "mbf") {
        return doom::mbf_compatibility;
    } else if (sv == "mbf21") {
        return doom::mbf21_compatibility;
    }

    return std::nullopt;
}

wad::Map* WadManager::getMap(const std::string& lumpName) {
    for (auto& map : getMaps()) {
        if (map->getId() == lumpName) return map;
    }

    return nullptr;
}

std::vector<std::string> WadManager::getDehackedLumps() {
    std::vector<std::string> ret;
    for (auto& wad : getWadList()) {
        for (auto& deh : wad->getDehackedLumps()) {
            ret.push_back(deh);
        }
    }
    return ret;
}

Preferences WadManager::getWadPreferences() {
    if (m_wadPreferences.has_value()) {
        return m_wadPreferences.value();
    }
    Preferences ret;

    auto data = getLumpData("DSDAPREF");
    if (!data.empty()) {
        std::string_view text(data.data(), data.size());

        for (auto&& part : text | std::views::split(std::string_view("\n\r"))) {
            std::string_view sv(part.begin(), part.end());
            if (sv.starts_with("use_mapinfo")) {
                ret.m_mapInfo = true;
            }
        }
    }

    m_wadPreferences = ret;
    return ret;
}

bool WadManager::lumpExists(const std::string& name) {
    for (auto& wad : getWadList()) {
        if (wad->getLump(name)) return true;
    }
    return false;
}

bool WadManager::pwadLumpExists(const std::string& name) {
    for (auto& wad : m_pwads) {
        if (wad.getLump(name)) return true;
    }
    return false;
}

std::shared_ptr<Texture> WadManager::getFuzzyTexture() {
    if (m_fuzzyTexture) return m_fuzzyTexture;

    // Darkness values for 1 to 5 iterations of fuzz darkening, derived from
    // dcolors.c by lovely847
    constexpr float FUZZ1 = 0.188235294117647058824;
    constexpr float FUZZ2 = 0.341176470588235294118;
    constexpr float FUZZ3 = 0.462745098039215686275;
    constexpr float FUZZ4 = 0.564705882352941176471;
    constexpr float FUZZ5 = 0.647058823529411764706;

    static std::array<float, 50> FUZZ = {FUZZ1, FUZZ2, FUZZ1, FUZZ2, FUZZ1, FUZZ1, FUZZ2, FUZZ1, FUZZ1, FUZZ2,
                                         FUZZ1, FUZZ1, FUZZ1, FUZZ2, FUZZ1, FUZZ1, FUZZ1, FUZZ2, FUZZ3, FUZZ4,
                                         FUZZ5, FUZZ1, FUZZ2, FUZZ3, FUZZ1, FUZZ1, FUZZ1, FUZZ1, FUZZ2, FUZZ1,
                                         FUZZ2, FUZZ1, FUZZ1, FUZZ2, FUZZ3, FUZZ1, FUZZ1, FUZZ2, FUZZ3, FUZZ4,
                                         FUZZ5, FUZZ1, FUZZ1, FUZZ1, FUZZ1, FUZZ2, FUZZ1, FUZZ1, FUZZ2, FUZZ1};

    m_fuzzyTexture = App::get()->getAssetManager()->getTexture(
        reinterpret_cast<uint8_t*>(FUZZ.data()), FUZZ.size(), 1, nvrhi::Format::R32_FLOAT);

    return m_fuzzyTexture;
}

const SpriteGPUData& WadManager::getSpriteGPUData(doom::Game& game) {
    if (!m_spriteGPUData.spriteRanges.empty()) return m_spriteGPUData;

    {
        std::vector<GPUSpriteFrame> flatData;

        auto& defs = game.m_spriteDefs;
        m_spriteGPUData.spriteRanges.resize(defs.size());

        for (size_t i = 0; i < defs.size(); i++) {
            auto& def = defs[i];

            m_spriteGPUData.spriteRanges[i] = flatData.size();

            for (auto& frame : def.m_spriteFrames) {
                auto& gpuFrame = flatData.emplace_back();
                for (size_t j = 0; j < frame.m_idx.size(); j++) gpuFrame.m_frames[j] = frame.m_idx[j];
                gpuFrame.m_flip = frame.m_flip;
                gpuFrame.m_rotate = frame.m_rotate;
            }
        }

        m_spriteGPUData.spriteDefBuffer = utils::getStructuredBuffer<GPUSpriteFrame>(
            App::get()->getDeviceManager(), flatData.size(), flatData.data());
    }

    {
        std::vector<GPUSpriteData> flatData;
        auto& sprites = WadManager::get()->getSprites();
        flatData.reserve(sprites.size());

        for (auto& sprite : sprites) {
            auto& gpuSprite = flatData.emplace_back();
            gpuSprite.m_width = sprite.m_texture->getWidth();
            gpuSprite.m_height = sprite.m_texture->getHeight();
            gpuSprite.m_leftOffset = sprite.m_patch->m_leftOffset;
            gpuSprite.m_topOffset = sprite.m_patch->m_topOffset;
        }

        m_spriteGPUData.spriteDataBuffer =
            utils::getStructuredBuffer<GPUSpriteData>(App::get()->getDeviceManager(), flatData.size(), flatData.data());
    }

    return m_spriteGPUData;
}