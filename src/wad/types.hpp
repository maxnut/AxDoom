#pragma once

#include "ankerl/unordered_dense.h"
#include <array>
#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

namespace wad {

    class Reader;

    struct Header {
        std::string m_identification;
        int32_t m_numLumps;
        int32_t m_directoryOffset;

        Header() = default;
        Header(Reader& reader);
        void read(Reader& reader);
    };

    struct LumpEntry {
        int32_t m_pos;
        int32_t m_size;
        std::string m_name;

        LumpEntry() = default;
        LumpEntry(Reader& reader);
        void read(Reader& reader);
    };

    struct Thing {
        int16_t m_xPosition;
        int16_t m_yPosition;
        int16_t m_angle;
        int16_t m_type;
        int16_t m_flags;

        Thing() = default;
        Thing(Reader& reader);
        void read(Reader& reader);
    };

    struct Linedef {
        uint64_t m_startVertex;
        uint64_t m_endVertex;
        int16_t m_flags;
        int16_t m_type;
        int16_t m_sectorTag;
        uint64_t m_frontSidedef;
        uint64_t m_backSidedef;

        Linedef() = default;
        Linedef(Reader& reader);
        void read(Reader& reader);
    };

    struct Sidedef {
        int16_t m_xOffset;
        int16_t m_yOffset;
        std::string m_upperTextureName;
        std::string m_lowerTextureName;
        std::string m_middleTextureName;
        int64_t m_sectorNumber;

        Sidedef() = default;
        Sidedef(Reader& reader);
        void read(Reader& reader);
    };

    struct Vertex {
        int16_t m_xPosition;
        int16_t m_yPosition;

        Vertex() = default;
        Vertex(Reader& reader);
        void read(Reader& reader);
    };

    struct Seg {
        int64_t m_startVertex;
        int64_t m_endVertex;
        int16_t m_angle = 0;
        int64_t m_linedef;
        int16_t m_direction;
        int16_t m_offset;
        
        uint64_t m_subsectorOpt = -1; // only present in glzsegs

        Seg() = default;
        void readDefault(Reader& reader);
        void readZNode(Reader& reader);
        void readZNode2(Reader& reader);
        void readV4(Reader& reader);
    };

    struct Subsector {
        int64_t m_numSeg;
        int64_t m_firstSeg;

        Subsector() = default;
        void readDefault(Reader& reader);
        void readZNode(Reader& reader);
        void readV4(Reader& reader);
    };

    struct Node {
        int64_t m_xPartitionStart;
        int64_t m_yPartitionStart;
        int64_t m_xPartitionChange;
        int64_t m_yPartitionChange;
        std::array<std::array<int16_t, 4>, 2> m_bbox;
        std::array<int64_t, 2> m_children;

        Node() = default;
        void readDefault(Reader& reader);
        void readZNode(Reader& reader, int glnode);
        void readV4(Reader& reader);
    };

    struct Sector {
        int16_t m_floorHeight;
        int16_t m_ceilingHeight;
        std::string m_floorTextureName;
        std::string m_ceilingTextureName;
        int16_t m_lightLevel;
        int16_t m_special;
        int16_t m_tag;

        Sector() = default;
        Sector(Reader& reader);
        void read(Reader& reader);
    };

    struct Color {
        uint8_t m_red;
        uint8_t m_green;
        uint8_t m_blue;

        Color() = default;
        Color(Reader& reader);
        void read(Reader& reader);
    };

    struct Playpal {
        std::array<Color, 256> m_color;

        Playpal() = default;
        Playpal(Reader& reader);
        void read(Reader& reader);
    };

    struct Colormap {
        std::array<uint8_t, 256> m_indices;

        Colormap() = default;
        Colormap(Reader& reader);
        void read(Reader& reader);
    };

    //https://doomwiki.org/wiki/Picture_format

    struct Post {
        uint8_t m_topDelta;
        std::vector<uint8_t> m_paletteIndices;

        Post() = default;
        Post(Reader& reader);
        void read(Reader& reader);
    };

    struct Patch {
        uint16_t m_width;
        uint16_t m_height;
        int16_t m_leftOffset;
        int16_t m_topOffset;
        std::vector<std::vector<Post>> m_posts;

        Patch() = default;
        Patch(Reader& reader);
        void read(Reader& reader);

        static bool checkValid(LumpEntry& lump, Reader& reader);
    };

    struct PatchNames {
        std::vector<std::string> m_patches;

        PatchNames() = default;
        PatchNames(Reader& reader);
        void read(Reader& reader);
    };

    struct MapPatch {
        int16_t m_xOrigin;
        int16_t m_yOrigin;
        int16_t m_patchIndex;
        int16_t m_stepDir;
        int16_t m_colorMap;

        MapPatch() = default;
        MapPatch(Reader& reader);
        void read(Reader& reader);
    };

    struct MapTexture {
        std::string m_name;
        bool m_masked; //?
        uint16_t m_width;
        uint16_t m_height;
        std::vector<MapPatch> m_patches;

        MapTexture() = default;
        MapTexture(Reader& reader);
        void read(Reader& reader);
    };

    struct TextureX {
        ankerl::unordered_dense::map<std::string, MapTexture> m_textures;

        TextureX() = default;
        TextureX(Reader& reader);
        void read(Reader& reader);
    };

    struct Flat {
        std::array<uint8_t, 4096> m_paletteIndices;

        Flat() = default;
        Flat(Reader& reader);
        void read(Reader& reader);

        static bool checkValid(LumpEntry& lump, Reader& reader);
    };

    struct Blockmap {
        struct BlockEntry {
            const int16_t* m_lines = nullptr;
            size_t m_count = 0;
        };

        int16_t m_xOrigin;
        int16_t m_yOrigin;
        int16_t m_columns;
        int16_t m_rows;
        std::vector<BlockEntry> m_blocklist;
        std::vector<int16_t> m_lumpData;
        
        void read(Reader& reader, size_t lumpSize);
    };

    struct Switch {
        std::string m_name1;
        std::string m_name2;
        short m_episode;

        Switch() = default;
        Switch(const std::string& name1, const std::string& name2, short episode) : m_name1(name1), m_name2(name2), m_episode(episode) {}
        Switch(Reader& reader);
        void read(Reader& reader);
    };

    struct AnimDef {
        signed char m_isTexture;
        std::string m_endName;
        std::string m_startName;
        int m_speed;

        AnimDef() = default;
        AnimDef(Reader& reader);
        void read(Reader& reader);
    };

}