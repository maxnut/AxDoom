#include "wad.hpp"
#include "wad/types.hpp"
#include "zlib/zlib.h"

#include <cstring>
#include <sstream>

namespace wad {

template <typename T>
void Wad::addLumpToArray(size_t lumpEntrySize, std::vector<T>& array, size_t size, Reader& reader) {
    const size_t number = size / lumpEntrySize;
    array.reserve(number);
    for (size_t i = 0; i < number; i++) {
        array.push_back(T(reader));
    }
}

template <typename T>
void Wad::addLumpToArray(size_t lumpEntrySize, std::vector<T>& array, size_t size, std::function<void(T&)> readFn) {
    const size_t number = size / lumpEntrySize;
    array.reserve(number);
    for (size_t i = 0; i < number; i++) {
        readFn(array.emplace_back());
    }
}

Wad::Wad(const std::string& path)
    : m_reader(path)
    , m_path(path) {
    std::stringstream ss(std::ios::in | std::ios::out | std::ios::binary);
    {
        m_reader.seek(0, std::ios::end);
        size_t size = m_reader.position();
        m_reader.seek(0, std::ios::beg);
        std::vector<char> data = m_reader.readBytes(size);
        ss.write(data.data(), data.size());
    }
    Reader memoryReader(ss);

    m_header = Header(memoryReader);

    memoryReader.seek(m_header.m_directoryOffset);

    for (int i = 0; i < m_header.m_numLumps; i++) {
        LumpEntry entry(memoryReader);
        addLump(entry.m_name, entry);
    }

    std::optional<Map> currentMap;
    std::vector<size_t> spriteLumpIdx;

    bool isSprites = false;

    for (size_t i = 0; i < m_directoryFastAccess.size(); i++) {
        auto& lumpEntry = m_directoryFastAccess[i];
        memoryReader.seek(lumpEntry.m_pos);

        // markers
        if (lumpEntry.m_size == 0) {
            if ((lumpEntry.m_name.starts_with("MAP") && lumpEntry.m_name != "MAPINFO") ||
                (lumpEntry.m_name.size() == 4 && lumpEntry.m_name.at(0) == 'E' && lumpEntry.m_name.at(2) == 'M')) {
                if (currentMap) {
                    currentMap->m_sizeInFile = (size_t)memoryReader.position() - currentMap->m_sizeInFile;
                    m_maps.push_back(currentMap.value());
                }

                currentMap = Map(lumpEntry.m_name);
                currentMap->m_lump = &lumpEntry;
                currentMap->m_positionInFile = currentMap->m_sizeInFile = memoryReader.position();

                if (lumpEntry.m_name.starts_with("MAP")) {
                    int u = (int(lumpEntry.m_name[4]) - '0');
                    int d = (int(lumpEntry.m_name[3]) - '0') * 10;
                    currentMap->m_mapNum = u + d;
                } else {
                    currentMap->m_episode = int(lumpEntry.m_name[1]) - '0';
                    currentMap->m_mapNum = int(lumpEntry.m_name[3]) - '0';
                }
            } else if (lumpEntry.m_name == "S_START") {
                isSprites = true;
            } else if (lumpEntry.m_name == "S_END") {
                isSprites = false;
            }
        }

        if (lumpEntry.m_name.starts_with("THINGS")) {
            currentMap->m_thingsLump = &lumpEntry;
        } else if (lumpEntry.m_name.starts_with("LINEDEFS")) {
            currentMap->m_linedefsLump = &lumpEntry;
        } else if (lumpEntry.m_name.starts_with("SIDEDEFS")) {
            currentMap->m_sidedefsLump = &lumpEntry;
        } else if (lumpEntry.m_name.starts_with("VERTEXES")) {
            currentMap->m_verticesLump = &lumpEntry;
        } else if (lumpEntry.m_name.starts_with("SEGS")) {
            currentMap->m_segsLump = &lumpEntry;
        } else if (lumpEntry.m_name.starts_with("SSECTORS")) {
            currentMap->m_subsectorsLump = &lumpEntry;
        } else if (lumpEntry.m_name.starts_with("NODES")) {
            currentMap->m_nodesLump = &lumpEntry;
        } else if (lumpEntry.m_name.starts_with("SECTORS")) {
            currentMap->m_sectorsLump = &lumpEntry;
        } else if (lumpEntry.m_name.starts_with("PLAYPAL")) {
            addLumpToArray<Playpal>(768, m_palettes, lumpEntry.m_size, memoryReader);
        } else if (lumpEntry.m_name.starts_with("COLORMAP")) {
            addLumpToArray<Colormap>(256, m_colomaps, lumpEntry.m_size, memoryReader);
        } else if (lumpEntry.m_name == "BLOCKMAP") {
            currentMap->m_blockmapLump = &lumpEntry;
        } else if (lumpEntry.m_name == "REJECT") {
            currentMap->m_rejectLump = &lumpEntry;
        } else if (lumpEntry.m_name == "PNAMES") {
            m_patchNames = PatchNames(memoryReader);
        } else if (lumpEntry.m_name == "TEXTURE1") {
            m_texture1 = TextureX(memoryReader);
        } else if (lumpEntry.m_name == "TEXTURE2") {
            m_texture2 = TextureX(memoryReader);
        } else if (lumpEntry.m_name == "SWITCHES") {
            addLumpToArray<Switch>(20, m_switches, lumpEntry.m_size, memoryReader);
        } else if (lumpEntry.m_name == "ANIMATED") {
            addLumpToArray<AnimDef>(23, m_animations, lumpEntry.m_size, memoryReader);
        } else if (lumpEntry.m_name == "DEHACKED") {
            memoryReader.seek(lumpEntry.m_pos);
            auto bytes = memoryReader.readBytes(lumpEntry.m_size);
            m_dehacked.emplace_back(bytes.begin(), bytes.end());
        } else {
            if (Patch::checkValid(lumpEntry, memoryReader)) {
                Patch patch(memoryReader);
                m_patches.insert({lumpEntry.m_name, patch});
                if (isSprites) spriteLumpIdx.push_back(i);
            } else if (Flat::checkValid(lumpEntry, memoryReader)) {
                Flat flat(memoryReader);
                m_flats.insert({lumpEntry.m_name, flat});
            } else if (Sound::checkValid(lumpEntry, memoryReader)) {
                m_sounds.insert({lumpEntry.m_name, Sound(memoryReader)});
            }
        }
    }

    if (currentMap) {
        m_maps.push_back(currentMap.value());
    }

    for (auto& map : m_maps) {
        determineNodeVersion(map);
    }

    for (size_t idx : spriteLumpIdx) {
        auto& lump = m_directoryFastAccess[idx];
        m_sprites.push_back({&lump, &m_patches[lump.m_name]});
    }

    for (const std::string& patchName : m_patchNames.m_patches) {
        if (m_patches.contains(patchName)) continue;

        auto patchLump = getLump(patchName);

        if (patchLump && patchLump->m_pos > 0 && Patch::checkValid(*patchLump, memoryReader)) {
            memoryReader.seek(patchLump->m_pos);

            Patch patch(memoryReader);
            m_patches.insert({patchName, patch});
        }
    }
}

void Wad::addLump(const std::string& name, LumpEntry& entry) {
    std::string newName = name;

    if (m_directory.find(newName) != m_directory.end()) {
        if (m_foundCount.find(name) == m_foundCount.end()) m_foundCount[name] = 0;

        m_foundCount[name]++;
        newName = name + "_" + std::to_string(m_foundCount[name]);
    }

    m_directoryFastAccess.push_back(entry);
    m_directory[newName] = m_directoryFastAccess.back();
}

std::vector<uint8_t> Wad::getPatchAsPixels(const Patch& patch, const Playpal& palette) {
    const int channels = 4;

    std::vector<uint8_t> pixels;
    pixels.resize(patch.m_width * patch.m_height * channels, 0);

    for (int x = 0; x < patch.m_width; x++) {
        for (const Post& p : patch.m_posts.at(x)) {
            for (int y = 0; y < p.m_paletteIndices.size(); y++) {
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

std::vector<uint8_t> Wad::getFlatAsPixels(const Flat& flat, const Playpal& palette) {
    const int channels = 4;
    const int w = 64, h = 64;

    std::vector<uint8_t> pixels;
    pixels.resize(w * h * channels, 0);

    for (int x = 0; x < w; x++) {
        for (int y = 0; y < h; y++) {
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

std::vector<uint16_t> Wad::getPatchAsIndices(const Patch& patch) {
    std::vector<uint16_t> pixels;
    pixels.resize(patch.m_width * patch.m_height, 0);

    for (int x = 0; x < patch.m_width; x++) {
        int top = -1;
        for (auto& p : patch.m_posts.at(x)) {
            if (p.m_topDelta <= top) {
                top += p.m_topDelta;
            } else {
                top = p.m_topDelta;
            }

            for (int y = 0; y < p.m_paletteIndices.size(); y++) {
                int yOffsetted = top + y;

                uint16_t index = p.m_paletteIndices.at(y);
                int dataIndex = (yOffsetted * patch.m_width + x);
                pixels[dataIndex] = index | 0x100;
            }
        }
    }
    return pixels;
}

std::vector<uint16_t> Wad::getFlatAsIndices(const Flat& flat) {
    const int w = 64, h = 64;

    std::vector<uint16_t> pixels;
    pixels.resize(w * h, 0x100);

    for (int x = 0; x < w; x++) {
        for (int y = 0; y < h; y++) {
            int paletteIdx = y * w + x;
            uint16_t value = flat.m_paletteIndices.at(paletteIdx);
            pixels[paletteIdx] = value | 0x100;
        }
    }
    return pixels;
}

void Wad::determineNodeVersion(Map& map) {
    map.m_nodeVersion = NodeVersion::DefaultBspNodes;

    if (checkForIdentifier(map.m_subsectorsLump, "ZGL") || checkForIdentifier(map.m_subsectorsLump, "XGL")) {
        map.m_zNodesLump = map.m_subsectorsLump;
    }

    if (checkForIdentifier(map.m_zNodesLump, "XGLN")) {
        map.m_nodeVersion = NodeVersion::ZDoomXGLNNodes;
    } else if (checkForIdentifier(map.m_zNodesLump, "ZGLN")) {
        map.m_nodeVersion = NodeVersion::ZDoomZGLNNodes;
    } else if (checkForIdentifier(map.m_zNodesLump, "ZGL2")) {
        map.m_nodeVersion = NodeVersion::ZDoomZGL2Nodes;
    } else if (checkForIdentifier(map.m_zNodesLump, "XGL2")) {
        map.m_nodeVersion = NodeVersion::ZDoomXGL2Nodes;
    } else if (checkForIdentifier(map.m_zNodesLump, "ZGL3")) {
        map.m_nodeVersion = NodeVersion::ZDoomZGL3Nodes;
    } else if (checkForIdentifier(map.m_zNodesLump, "XGL3")) {
        map.m_nodeVersion = NodeVersion::ZDoomXGL3Nodes;
    } else if (checkForIdentifier(map.m_nodesLump, "XNOD")) {
        map.m_nodeVersion = NodeVersion::ZDoomXNODNodes;
    } else if (checkForIdentifier(map.m_nodesLump, "ZNOD")) {
        map.m_nodeVersion = NodeVersion::ZDoomZNODNodes;
    } else if (checkForIdentifier(map.m_nodesLump, "xNd4\0\0\0\0")) {
        map.m_nodeVersion = NodeVersion::DeepBspV4Nodes;
    }
}

bool Wad::checkForIdentifier(LumpEntry* lump, const std::string& id) {
    if (!lump) return false;
    std::streamoff org = m_reader.position();
    m_reader.seek(lump->m_pos);
    auto comp = m_reader.readBytes(id.size());
    bool res = std::memcmp(id.data(), comp.data(), id.size()) == 0;
    m_reader.seek(org);
    return res;
}

static int inflateMemoryWithHint(
    unsigned char* in, int64_t inLength, unsigned char** out, int64_t* outLength, int64_t outLengthHint) {
    /* ret value */
    int err = Z_OK;

    int64_t bufferSize = outLengthHint;
    *out = (unsigned char*)malloc(bufferSize);

    z_stream d_stream; /* decompression stream */
    d_stream.zalloc = (alloc_func)0;
    d_stream.zfree = (free_func)0;
    d_stream.opaque = (voidpf)0;

    d_stream.next_in = in;
    d_stream.avail_in = static_cast<unsigned int>(inLength);
    d_stream.next_out = *out;
    d_stream.avail_out = static_cast<unsigned int>(bufferSize);

    /* window size to hold 256k */
    if ((err = inflateInit2(&d_stream, 15 + 32)) != Z_OK) return err;

    for (;;) {
        err = inflate(&d_stream, Z_NO_FLUSH);

        if (err == Z_STREAM_END) {
            break;
        }

        switch (err) {
        case Z_NEED_DICT:
            err = Z_DATA_ERROR;
        case Z_DATA_ERROR:
        case Z_MEM_ERROR:
            inflateEnd(&d_stream);
            return err;
        }

        static constexpr size_t BUFFER_INC_FACTOR = 2;

        // not enough memory ?
        if (err != Z_STREAM_END) {
            *out = (unsigned char*)realloc(*out, bufferSize * BUFFER_INC_FACTOR);

            /* not enough memory, ouch */
            if (!*out) {
                inflateEnd(&d_stream);
                return Z_MEM_ERROR;
            }

            d_stream.next_out = *out + bufferSize;
            d_stream.avail_out = static_cast<unsigned int>(bufferSize);
            bufferSize *= BUFFER_INC_FACTOR;
        }
    }

    *outLength = bufferSize - d_stream.avail_out;
    err = inflateEnd(&d_stream);
    return err;
}

static int64_t inflateMemoryWithHint(unsigned char* in, int64_t inLength, unsigned char** out, int64_t outLengthHint) {
    int64_t outLength = 0;
    int err = inflateMemoryWithHint(in, inLength, out, &outLength, outLengthHint);

    if (err != Z_OK || *out == nullptr) {
        if (err == Z_MEM_ERROR) {
            std::cout << "Out of memory while decompressing map data!";
        } else if (err == Z_VERSION_ERROR) {
            std::cout << "Incompatible zlib version!";
        } else if (err == Z_DATA_ERROR) {
            std::cout << "Incorrect zlib compressed data!";
        } else {
            std::cout << "Unknown error while decompressing map data! " << err;
        }

        if (*out) {
            free(*out);
            *out = nullptr;
        }
        outLength = 0;
    }

    return outLength;
}

static int64_t inflateMemory(unsigned char* in, int64_t inLength, unsigned char** out) {
    return inflateMemoryWithHint(in, inLength, out, (size_t)256 * (size_t)1024);
}

void Wad::loadZNodes(Map& map, LumpEntry* lump, int glnodes, Reader& reader) {
    reader.seek(lump->m_pos + 4 - map.m_positionInFile);
    std::stringstream ss(std::ios::in | std::ios::out | std::ios::binary);

    if (map.m_nodeVersion == NodeVersion::ZDoomZNODNodes || map.m_nodeVersion == NodeVersion::ZDoomZGLNNodes ||
        map.m_nodeVersion == NodeVersion::ZDoomZGL2Nodes || map.m_nodeVersion == NodeVersion::ZDoomZGL3Nodes) {
        std::vector<char> data = reader.readBytes(lump->m_size - 4);
        unsigned char* a = nullptr;
        int64_t len = inflateMemory((unsigned char*)data.data(), data.size(), &a);
        ss.write((char*)a, len);
    } else {
        std::vector<char> data = reader.readBytes(lump->m_size - 4);
        ss.write(data.data(), data.size());
    }

    Reader memoryReader(ss);
    uint32_t originalVertices = memoryReader.readUInt();
    uint32_t newVertices = memoryReader.readUInt();

    if (originalVertices != map.getVertices().size()) {
        abort();
    }

    map.m_originalVerticesSize = map.m_vertices.size();
    map.m_vertices.resize(originalVertices + newVertices);

    for (size_t i = 0; i < newVertices; i++) {
        wad::Vertex& vert = map.m_vertices[i + originalVertices];
        vert.m_xPosition = memoryReader.readInt();
        vert.m_yPosition = memoryReader.readInt();
    }

    uint32_t numSubs = memoryReader.readUInt();
    map.m_subsectors.resize(numSubs);
    int curSeg = 0;
    for (size_t i = 0; i < map.m_subsectors.size(); i++) {
        wad::Subsector& sub = map.m_subsectors[i];
        sub.m_firstSeg = curSeg;
        sub.readZNode(memoryReader);
        curSeg += sub.m_numSeg;
    }

    uint32_t numSeg = memoryReader.readUInt();

    if (numSeg != curSeg) {
        abort();
    }

    map.m_segs.resize(numSeg);

    if (glnodes == 0) {
        for (size_t i = 0; i < numSeg; i++) {
            wad::Seg& seg = map.m_segs[i];
            seg.readZNode(memoryReader);
        }
    } else {
        for (size_t i = 0; i < map.m_subsectors.size(); i++) {
            for (size_t j = 0; j < map.m_subsectors[i].m_numSeg; j++) {
                wad::Seg& seg = map.m_segs[map.m_subsectors[i].m_firstSeg + j];
                if (glnodes < 2)
                    seg.readZNode(memoryReader);
                else
                    seg.readZNode2(memoryReader);
                seg.m_subsectorOpt = i;
            }
        }
    }

    uint32_t numNodes = memoryReader.readUInt();
    map.m_nodes.resize(numNodes);
    for (size_t i = 0; i < numNodes; i++) {
        map.m_nodes[i].readZNode(memoryReader, glnodes);
    }
}

void Wad::loadMap(Map& map) {
    m_reader.seek(map.m_thingsLump->m_pos);

    std::stringstream ss(std::ios::in | std::ios::out | std::ios::binary);
    {
        std::vector<char> data = m_reader.readBytes(map.m_sizeInFile);
        ss.write(data.data(), data.size());
    }
    Reader memoryReader(ss);

    addLumpToArray<Thing>(10, map.m_things, map.m_thingsLump->m_size, memoryReader);
    memoryReader.seek(map.m_linedefsLump->m_pos - map.m_positionInFile);
    addLumpToArray<Linedef>(14, map.m_linedefs, map.m_linedefsLump->m_size, memoryReader);
    memoryReader.seek(map.m_sidedefsLump->m_pos - map.m_positionInFile);
    addLumpToArray<Sidedef>(30, map.m_sidedefs, map.m_sidedefsLump->m_size, memoryReader);
    memoryReader.seek(map.m_verticesLump->m_pos - map.m_positionInFile);
    addLumpToArray<Vertex>(4, map.m_vertices, map.m_verticesLump->m_size, memoryReader);
    map.m_originalVerticesSize = map.m_vertices.size();
    memoryReader.seek(map.m_sectorsLump->m_pos - map.m_positionInFile);
    addLumpToArray<Sector>(26, map.m_sectors, map.m_sectorsLump->m_size, memoryReader);
    {
        memoryReader.seek(map.m_rejectLump->m_pos - map.m_positionInFile);
        auto rejectData = memoryReader.readBytes(map.m_rejectLump->m_size);
        map.m_reject.resize(rejectData.size());
        std::transform(rejectData.begin(), rejectData.end(), map.m_reject.begin(), [](char c) { return (uint8_t)c; });
    }
    if (map.m_blockmapLump->m_size > 0 &&
        !(map.m_blockmapLump->m_size < 8 || (map.m_blockmapLump->m_size / 2) >= 0x10000)) {
        memoryReader.seek(map.m_blockmapLump->m_pos - map.m_positionInFile);
        map.m_blockmap.read(memoryReader, map.m_blockmapLump->m_size);
    }
    switch (map.m_nodeVersion) {
    case NodeVersion::DefaultBspNodes: {
        memoryReader.seek(map.m_subsectorsLump->m_pos - map.m_positionInFile);
        addLumpToArray<Subsector>(
            4, map.m_subsectors, map.m_subsectorsLump->m_size, [&](Subsector& e) { e.readDefault(memoryReader); });
        memoryReader.seek(map.m_nodesLump->m_pos - map.m_positionInFile);
        addLumpToArray<Node>(28, map.m_nodes, map.m_nodesLump->m_size, [&](Node& e) { e.readDefault(memoryReader); });
        memoryReader.seek(map.m_segsLump->m_pos - map.m_positionInFile);
        addLumpToArray<Seg>(12, map.m_segs, map.m_segsLump->m_size, [&](Seg& e) { e.readDefault(memoryReader); });
        break;
    }
    case NodeVersion::DeepBspV4Nodes: {
        memoryReader.seek(map.m_subsectorsLump->m_pos + 8 - map.m_positionInFile);
        addLumpToArray<Subsector>(
            6, map.m_subsectors, map.m_subsectorsLump->m_size, [&](Subsector& e) { e.readV4(memoryReader); });
        memoryReader.seek(map.m_nodesLump->m_pos + 8 - map.m_positionInFile);
        addLumpToArray<Node>(32, map.m_nodes, map.m_nodesLump->m_size, [&](Node& e) { e.readV4(memoryReader); });
        memoryReader.seek(map.m_segsLump->m_pos - map.m_positionInFile);
        addLumpToArray<Seg>(16, map.m_segs, map.m_segsLump->m_size, [&](Seg& e) { e.readV4(memoryReader); });
        break;
    }
    case NodeVersion::ZDoomXNODNodes:
    case NodeVersion::ZDoomZNODNodes: {
        loadZNodes(map, map.m_nodesLump, 0, memoryReader);
        break;
    }
    case NodeVersion::ZDoomXGLNNodes:
    case NodeVersion::ZDoomZGLNNodes: {
        loadZNodes(map, map.m_zNodesLump, 1, memoryReader);
        break;
    }
    case NodeVersion::ZDoomXGL2Nodes:
    case NodeVersion::ZDoomZGL2Nodes: {
        loadZNodes(map, map.m_zNodesLump, 2, memoryReader);
        break;
    }
    case NodeVersion::ZDoomXGL3Nodes:
    case NodeVersion::ZDoomZGL3Nodes: {
        loadZNodes(map, map.m_zNodesLump, 3, memoryReader);
        break;
    }
    case NodeVersion::Unknown:
    case NodeVersion::Count:
        break;
    }
    map.m_loaded = true;
}

void Wad::unloadMap(Map& map) {
    map.m_things.clear();
    map.m_linedefs.clear();
    map.m_sidedefs.clear();
    map.m_vertices.clear();
    map.m_sectors.clear();
    map.m_blockmap = Blockmap{};
    map.m_subsectors.clear();
    map.m_nodes.clear();
    map.m_segs.clear();
    map.m_reject.clear();
    map.m_loaded = false;
}

std::vector<char> Wad::getLumpData(const LumpEntry& entry) {
    m_reader.seek(entry.m_pos);
    return m_reader.readBytes(entry.m_size);
}

}