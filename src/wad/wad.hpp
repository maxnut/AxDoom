#pragma once

#include "reader.hpp"
#include "types.hpp"

namespace wad {
enum class NodeVersion {
    Unknown = -1,
    DefaultBspNodes,
    DeepBspV4Nodes,
    ZDoomXNODNodes,
    ZDoomZNODNodes,
    ZDoomXGLNNodes,
    ZDoomZGLNNodes,
    ZDoomXGL2Nodes,
    ZDoomZGL2Nodes,
    ZDoomXGL3Nodes,
    ZDoomZGL3Nodes,
    Count
};

class Map {
public:
    Map(const std::string& id)
        : m_id(id) {}
    Map() = default;

    bool isLoaded() const { return m_loaded; }
    const std::string& getId() const { return m_id; }
    const std::vector<Thing>& getThings() const { return m_things; }
    const std::vector<Linedef>& getLinedefs() const { return m_linedefs; }
    const std::vector<Sidedef>& getSidedefs() const { return m_sidedefs; }
    const std::vector<Vertex>& getVertices() const { return m_vertices; }
    const std::vector<Seg>& getSegs() const { return m_segs; }
    const std::vector<Subsector>& getSubsectors() const { return m_subsectors; }
    const std::vector<Node>& getNodes() const { return m_nodes; }
    const std::vector<Sector>& getSectors() const { return m_sectors; }
    const std::vector<uint8_t>& getReject() const { return m_reject; }
    const Blockmap& getBlockmap() const { return m_blockmap; }
    NodeVersion getNodeVersion() const { return m_nodeVersion; }
    size_t getOriginalVerticesSize() const { return m_originalVerticesSize; }
    int getEpisode() const { return m_episode; }
    int getMapNumber() const { return m_mapNum; }

private:
    std::string m_id;

    std::vector<Thing> m_things;
    std::vector<Linedef> m_linedefs;
    std::vector<Sidedef> m_sidedefs;
    std::vector<Vertex> m_vertices;
    std::vector<Seg> m_segs;
    std::vector<Subsector> m_subsectors;
    std::vector<Node> m_nodes;
    std::vector<Sector> m_sectors;
    std::vector<uint8_t> m_reject;
    Blockmap m_blockmap;
    NodeVersion m_nodeVersion = NodeVersion::Unknown;
    size_t m_originalVerticesSize = 0;
    bool m_loaded = false;
    LumpEntry* m_lump = nullptr;
    LumpEntry* m_thingsLump = nullptr;
    LumpEntry* m_linedefsLump = nullptr;
    LumpEntry* m_sidedefsLump = nullptr;
    LumpEntry* m_verticesLump = nullptr;
    LumpEntry* m_segsLump = nullptr;
    LumpEntry* m_subsectorsLump = nullptr;
    LumpEntry* m_nodesLump = nullptr;
    LumpEntry* m_sectorsLump = nullptr;
    LumpEntry* m_rejectLump = nullptr;
    LumpEntry* m_blockmapLump = nullptr;
    LumpEntry* m_behaviorLump = nullptr;
    LumpEntry* m_zNodesLump = nullptr;
    int m_episode = 1;
    int m_mapNum = 1;
    size_t m_positionInFile = 0;
    size_t m_sizeInFile = 0;

friend class Wad;
};

class Wad {
public:
    Wad(const std::string& path);
    Wad(const Wad&) = delete;
    Wad& operator=(const Wad&) = delete;
    Wad(Wad&&) = default;
    Wad& operator=(Wad&&) = delete;

    void loadMap(Map& map);
    void unloadMap(Map& map);

    Header getHeader() const { return m_header; }
    const PatchNames& getPatchNames() const { return m_patchNames; }
    const TextureX& getTexture1() const { return m_texture1; }
    const TextureX& getTexture2() const { return m_texture2; }

    const std::vector<LumpEntry>& getDirectory() const { return m_directoryFastAccess; }
    std::vector<Map>& getMaps() { return m_maps; }
    const std::vector<Playpal>& getPalettes() const { return m_palettes; }
    const std::vector<Colormap>& getColormaps() const { return m_colomaps; }
    const ankerl::unordered_dense::map<std::string, Patch>& getPatches() const { return m_patches; }
    const ankerl::unordered_dense::map<std::string, Flat>& getFlats() const { return m_flats; }
    const std::vector<std::pair<LumpEntry*, Patch*>>& getSprites() const { return m_sprites; }
    const ankerl::unordered_dense::map<std::string, Sound>& getSounds() const { return m_sounds; }
    const std::vector<Switch>& getSwitches() const { return m_switches; }
    const std::vector<AnimDef>& getAnimations() const { return m_animations; }
    const std::vector<std::string>& getDehackedLumps() const { return m_dehacked; }
    const std::string& getPath() const { return m_path; }

    std::optional<LumpEntry> getLump(const std::string& name) {
        if (m_directory.find(name) == m_directory.end())
            return std::nullopt;
        return m_directory.at(name);
    }
    std::vector<char> getLumpData(const LumpEntry& entry);
    const std::vector<LumpEntry>& getLumps() const { return m_directoryFastAccess; }

    static std::vector<uint8_t> getPatchAsPixels(const Patch& patch, const Playpal& palette);
    static std::vector<uint8_t> getFlatAsPixels(const Flat& flat, const Playpal& palette);
    static std::vector<uint16_t> getPatchAsIndices(const Patch& patch);
    static std::vector<uint16_t> getFlatAsIndices(const Flat& flat);

private:
    void addLump(const std::string& name, LumpEntry& lump);

    template <typename T> void addLumpToArray(size_t lumpEntrySize, std::vector<T>& array, size_t size, Reader& reader);

    template <typename T>
    void addLumpToArray(size_t lumpEntrySize, std::vector<T>& array, size_t size, std::function<void(T&)> readFn);

    void determineNodeVersion(Map& map);
    void loadZNodes(Map& map, LumpEntry* lump, int glnodes, Reader& reader);
    bool checkForIdentifier(LumpEntry* lump, const std::string& id);

private:
    Header m_header;
    std::unordered_map<std::string, LumpEntry> m_directory;
    std::vector<LumpEntry> m_directoryFastAccess;

    //lumps
    std::vector<Map> m_maps;
    std::vector<Playpal> m_palettes;
    std::vector<Colormap> m_colomaps;
    std::vector<Switch> m_switches;
    std::vector<AnimDef> m_animations;
    std::vector<std::pair<LumpEntry*, Patch*>> m_sprites;
    std::vector<std::string> m_dehacked;
    ankerl::unordered_dense::map<std::string, Sound> m_sounds;
    ankerl::unordered_dense::map<std::string, Patch> m_patches;
    ankerl::unordered_dense::map<std::string, Flat> m_flats;
    ankerl::unordered_dense::map<std::string, size_t> m_foundCount;

    PatchNames m_patchNames;
    TextureX m_texture1;
    TextureX m_texture2;

    Reader m_reader;

    std::string m_path;
};
}