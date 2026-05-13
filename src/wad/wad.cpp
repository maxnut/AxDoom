#include "wad.hpp"
#include "util.hpp"

#include <cstring>
#include <optional>

namespace wad {

    template <typename T>
    void Wad::addLumpToArray(size_t lumpSize, std::vector<T>& array, LumpEntry& lumpEntry) {
        const size_t number = lumpEntry.m_size / lumpSize; 

        for (size_t i = 0; i < number; i++) {
            array.push_back(T(m_reader));
        }
    }

    Wad::Wad(const std::string& path) {
        m_reader = Reader(path);

        m_header = Header(m_reader);

        m_reader.seek(m_header.m_directoryOffset);

        for (int i = 0; i < m_header.m_numLumps; i++) {
            LumpEntry entry(m_reader);
            addLump(entry.m_name, entry);
        }

        std::optional<Map> currentMap;
        std::vector<size_t> spriteLumpIdx;

        bool isSprites = false;

        for(size_t i = 0; i < m_directoryFastAccess.size(); i++) {
            auto& lumpEntry = m_directoryFastAccess[i];
            m_reader.seek(lumpEntry.m_pos);

            // markers
            if(lumpEntry.m_size == 0) {
                if((lumpEntry.m_name.starts_with("MAP") && lumpEntry.m_name != "MAPINFO") || (lumpEntry.m_name.size() == 4 && lumpEntry.m_name.at(0) == 'E' && lumpEntry.m_name.at(2) == 'M')) {
                    if(currentMap)
                        m_maps.push_back(currentMap.value());
                    
                    currentMap = Map(lumpEntry.m_name);
                    currentMap->m_lump = &lumpEntry;
                }
                else if(lumpEntry.m_name == "S_START") {
                    isSprites = true;
                }
                else if(lumpEntry.m_name == "S_END") {
                    isSprites = false;
                }
            }

            if(lumpEntry.m_name.starts_with("THINGS")) {
                currentMap->m_thingsLump = &lumpEntry;
                addLumpToArray<Thing>(10, currentMap->m_things, lumpEntry);
            }
            else if(lumpEntry.m_name.starts_with("LINEDEFS")) {
                currentMap->m_linedefsLump = &lumpEntry;
                addLumpToArray<Linedef>(14, currentMap->m_linedefs, lumpEntry);
            }
            else if(lumpEntry.m_name.starts_with("SIDEDEFS")) {
                currentMap->m_sidedefsLump = &lumpEntry;
                addLumpToArray<Sidedef>(30, currentMap->m_sidedefs, lumpEntry);
            }
            else if(lumpEntry.m_name.starts_with("VERTEXES")) {
                currentMap->m_verticesLump = &lumpEntry;
                addLumpToArray<Vertex>(4, currentMap->m_vertices, lumpEntry);
            }
            else if(lumpEntry.m_name.starts_with("SEGS")) {
                currentMap->m_segsLump = &lumpEntry;
            }
            else if(lumpEntry.m_name.starts_with("SSECTORS")) {
                currentMap->m_subsectorsLump = &lumpEntry;
            }
            else if(lumpEntry.m_name.starts_with("NODES")) {
                currentMap->m_nodesLump = &lumpEntry;
            }
            else if(lumpEntry.m_name.starts_with("SECTORS")) {
                currentMap->m_sectorsLump = &lumpEntry;
                addLumpToArray<Sector>(26, currentMap->m_sectors, lumpEntry);
            }
            else if(lumpEntry.m_name.starts_with("PLAYPAL")) {
                addLumpToArray<Playpal>(768, m_palettes, lumpEntry);
            }
            else if(lumpEntry.m_name == "BLOCKMAP") {
                currentMap->m_blockmapLump = &lumpEntry;
                currentMap->m_blockmap.read(m_reader, lumpEntry.m_size);
            }
            else if(lumpEntry.m_name == "PNAMES") {
                m_patchNames = PatchNames(m_reader);
            }
            else if(lumpEntry.m_name == "TEXTURE1") {
                m_texture1 = TextureX(m_reader);
            }
            else if(lumpEntry.m_name == "TEXTURE2") {
                m_texture2 = TextureX(m_reader);
            }
            else { //manually check types
                if(Patch::checkValid(lumpEntry, m_reader)) {
                    Patch patch(m_reader);
                    m_patches.insert({lumpEntry.m_name, patch});
                    if(isSprites) spriteLumpIdx.push_back(i);
                }
                else if(Flat::checkValid(lumpEntry, m_reader)) {
                    Flat flat(m_reader);
                    m_flats.insert({lumpEntry.m_name, flat});
                }
            }
        }

        if(currentMap) {
            m_maps.push_back(currentMap.value());
        }

        for(auto& map : m_maps) {
            determineNodeVersion(map);
        }

        for(size_t idx : spriteLumpIdx) {
            auto& lump = m_directoryFastAccess[idx];
            m_sprites.push_back({&lump, &m_patches[lump.m_name]});
        }

        for(const std::string& patchName : m_patchNames.m_patches) {
            if(m_patches.contains(patchName))
                continue;

            LumpEntry* patchLump = getLump(patchName);

            if(patchLump && patchLump->m_pos > 0 && Patch::checkValid(*patchLump, m_reader)) {
                m_reader.seek(patchLump->m_pos);

                Patch patch(m_reader);
                m_patches.insert({patchName, patch});
            }
        }
    }

    void Wad::addLump(const std::string& name, LumpEntry& entry) {
        std::string newName = name;

        if(m_directory.find(newName) != m_directory.end()) {
            if(m_foundCount.find(name) == m_foundCount.end())
                m_foundCount[name] = 0;
            
            m_foundCount[name]++;
            newName = name + "_" + std::to_string(m_foundCount[name]);
        }

        m_directoryFastAccess.push_back(entry);
        m_directory[newName] = m_directoryFastAccess.back();
    }

    std::vector<unsigned char> Wad::getPatchAsPixels(Patch& patch, const Playpal& palette) {
        const int channels = 4;

        std::vector<unsigned char> pixels;
        pixels.resize(patch.m_width * patch.m_height * channels, 0);

        for(int x = 0; x < patch.m_width; x++) {
            for(Post& p : patch.m_posts.at(x)) {
                for(int y = 0; y < p.m_paletteIndices.size(); y++) {
                    int yOffsetted = p.m_topDelta + y;

                    int index = p.m_paletteIndices.at(y);
                    Color c = palette.m_color.at(index);
                    int dataIndex = (yOffsetted * patch.m_width + x) * channels;

                    pixels[dataIndex] = c.m_red;
                    pixels[dataIndex + 1] = c.m_green;
                    pixels[dataIndex + 2] = c.m_blue;
                    pixels[dataIndex + 3] = 255;
                }
            }
        }

        return pixels;
    }

    std::vector<unsigned char> Wad::getTextureAsPixels(MapTexture& texture, const Playpal& palette) {
        const int channels = 4;

        std::vector<unsigned char> pixels;
        pixels.resize(texture.m_width * texture.m_height * channels, 0);

        for(MapPatch& mappatch : texture.m_patches) {
            const std::string& patchName = m_patchNames.m_patches.at(mappatch.m_patchIndex);

            if(!m_patches.contains(patchName))
                continue;

            Patch& patch = m_patches.at(patchName);
            std::vector<unsigned char> patchPixels = getPatchAsPixels(patch, palette);

            for(int x = 0; x < patch.m_width; x++) {
                for(int y = 0; y < patch.m_height; y++) {
                    int pixelX = mappatch.m_xOrigin + x;
                    int pixelY = mappatch.m_yOrigin + y;

                    if(pixelX < 0 || pixelX >= texture.m_width || pixelY < 0 || pixelY >= texture.m_height)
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

        return pixels;
    }

    std::vector<unsigned char> Wad::getFlatAsPixels(Flat& flat, const Playpal& palette) {
        const int channels = 4;
        const int w = 64, h = 64;

        std::vector<unsigned char> pixels;
        pixels.resize(64 * w * channels, 0);

        for(int x = 0; x < w; x++) {
            for(int y = 0; y < h; y++) {
                int paletteIdx = y * w + x;
                int idx = paletteIdx * channels;

                Color c = palette.m_color.at(flat.m_paletteIndices.at(paletteIdx));

                pixels[idx] = c.m_red;
                pixels[idx + 1] = c.m_green;
                pixels[idx + 2] = c.m_blue;
                pixels[idx + 3] = 255;
            }
        }

        return pixels;
    }

    void Wad::determineNodeVersion(Map& map) {
        map.m_nodeVersion = NodeVersion::DefaultBspNodes;

        if(checkForIdentifier(map.m_subsectorsLump, "ZGL") || checkForIdentifier(map.m_subsectorsLump, "XGL")) {
            map.m_zNodesLump = map.m_subsectorsLump;
        }

        if(checkForIdentifier(map.m_zNodesLump, "XGLN")) {
            map.m_nodeVersion = NodeVersion::ZDoomXGLNNodes;
        }
        else if(checkForIdentifier(map.m_zNodesLump, "ZGLN")) {
            map.m_nodeVersion = NodeVersion::ZDoomZGLNNodes;
        }
        else if(checkForIdentifier(map.m_zNodesLump, "ZGL2")) {
            map.m_nodeVersion = NodeVersion::ZDoomZGL2Nodes;
        }
        else if(checkForIdentifier(map.m_zNodesLump, "XGL2")) {
            map.m_nodeVersion = NodeVersion::ZDoomXGL2Nodes;
        }
        else if(checkForIdentifier(map.m_zNodesLump, "ZGL3")) {
            map.m_nodeVersion = NodeVersion::ZDoomZGL3Nodes;
        }
        else if(checkForIdentifier(map.m_zNodesLump, "XGL3")) {
            map.m_nodeVersion = NodeVersion::ZDoomXGL3Nodes;
        }
        else if(checkForIdentifier(map.m_nodesLump, "XNOD")) {
            map.m_nodeVersion = NodeVersion::ZDoomXNODNodes;
        }
        else if(checkForIdentifier(map.m_nodesLump, "ZNOD")) {
            map.m_nodeVersion = NodeVersion::ZDoomZNODNodes;
        }
        else if(checkForIdentifier(map.m_nodesLump, "xNd4\0\0\0\0")) {
            map.m_nodeVersion = NodeVersion::DeepBspV4Nodes;
        }
    }

    bool Wad::checkForIdentifier(LumpEntry* lump, const std::string& id) {
        if(!lump) return false;
        std::streamoff org = m_reader.position();
        m_reader.seek(lump->m_pos);
        auto comp = m_reader.readBytes(id.size());
        bool res = std::memcmp(id.data(), comp.data(), id.size()) == 0;
        m_reader.seek(org);
        return res;
    }

}