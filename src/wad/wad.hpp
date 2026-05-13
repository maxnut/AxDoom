#pragma once

#include "reader.hpp"
#include "types.hpp"

#include <unordered_map>

namespace wad
{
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

    struct Map {
        std::string m_id;

        std::vector<Thing> m_things;
        std::vector<Linedef> m_linedefs;
        std::vector<Sidedef> m_sidedefs;
        std::vector<Vertex> m_vertices;
        std::vector<Seg> m_segs;
        std::vector<Subsector> m_subsectors;
        std::vector<Node> m_nodes;
        std::vector<Sector> m_sectors;
        Blockmap m_blockmap;
        NodeVersion m_nodeVersion = NodeVersion::Unknown;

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

        Map(const std::string& id) : m_id(id) {}
        Map() = default;
    };

    class Wad
    {
    public:
        Wad(const std::string& path);
        Wad() = default;

        Header getHeader() const { return m_header; }
        PatchNames getPatchNames() const { return m_patchNames; }
        TextureX getTexture1() const { return m_texture1; }
        TextureX getTexture2() const { return m_texture2; }

        const std::vector<LumpEntry>& getDirectory() const { return m_directoryFastAccess; }
        const std::vector<Map>& getMaps() const { return m_maps; }
        const std::vector<Playpal>& getPalettes() const { return m_palettes; }
        const std::unordered_map<std::string, Patch>& getPatches() const { return m_patches; }
        const std::unordered_map<std::string, Flat>& getFlats() const { return m_flats; }
        const std::vector<std::pair<LumpEntry*, Patch*>>& getSprites() const { return m_sprites; }

        LumpEntry* getLump(const std::string& name) { 
            if(m_directory.find(name) == m_directory.end()) return nullptr;
            return &m_directory.at(name); 
        }

        std::vector<unsigned char> getPatchAsPixels(Patch& patch, const Playpal& palette);
        std::vector<unsigned char> getTextureAsPixels(MapTexture& texture, const Playpal& palette);
        std::vector<unsigned char> getFlatAsPixels(Flat& flat, const Playpal& palette);

    private:

        void addLump(const std::string& name, LumpEntry& lump);

        template <typename T>
        void addLumpToArray(size_t lumpSize, std::vector<T>& array, LumpEntry& lumpEntry);

        void determineNodeVersion(Map& map);
        bool checkForIdentifier(LumpEntry* lump, const std::string& id);

    private:
        Header m_header;
        std::unordered_map<std::string, LumpEntry> m_directory;
        std::vector<LumpEntry> m_directoryFastAccess;

        //lumps
        std::vector<Map> m_maps;
        std::vector<Playpal> m_palettes;
        std::vector<std::pair<LumpEntry*, Patch*>> m_sprites;
        std::unordered_map<std::string, Patch> m_patches;
        std::unordered_map<std::string, Flat> m_flats;
        std::unordered_map<std::string, size_t> m_foundCount;
        
        PatchNames m_patchNames;
        TextureX m_texture1;
        TextureX m_texture2;

        Reader m_reader;
    };
}