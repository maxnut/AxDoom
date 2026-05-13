#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace wad {

    class Reader;

    enum LumpType {
        UNKNOWN,
        PATCH
    };

    struct Type {
        virtual void read(Reader& reader) = 0;
        virtual void print() = 0;
    };

    struct Header : public Type {
        std::string m_identification;
        int32_t m_numLumps;
        int32_t m_directoryOffset;

        Header() = default;
        Header(Reader& reader);
        void read(Reader& reader) override;
        void print() override;
    };

    struct LumpEntry : public Type {
        int32_t m_pos;
        int32_t m_size;
        std::string m_name;

        LumpEntry() = default;
        LumpEntry(Reader& reader);
        void read(Reader& reader) override;
        void print() override;
    };

    struct Thing : public Type {
        int16_t m_xPosition;
        int16_t m_yPosition;
        int16_t m_angle;
        int16_t m_type;
        int16_t m_flags;

        Thing() = default;
        Thing(Reader& reader);
        void read(Reader& reader) override;
        void print() override;
    };

    struct Linedef : public Type {
        uint16_t m_startVertex;
        uint16_t m_endVertex;
        int16_t m_flags;
        int16_t m_type;
        int16_t m_sectorTag;
        uint16_t m_frontSidedef;
        
        uint16_t m_backSidedef;
        Linedef() = default;
        Linedef(Reader& reader);
        void read(Reader& reader) override;
        void print() override;
    };

    struct Sidedef : public Type {
        int16_t m_xOffset;
        int16_t m_yOffset;
        std::string m_upperTextureName;
        std::string m_lowerTextureName;
        std::string m_middleTextureName;
        int16_t m_sectorNumber;

        Sidedef() = default;
        Sidedef(Reader& reader);
        void read(Reader& reader) override;
        void print() override;
    };

    struct Vertex : public Type {
        int16_t m_xPosition;
        int16_t m_yPosition;

        Vertex() = default;
        Vertex(Reader& reader);
        void read(Reader& reader) override;
        void print() override;
    };

    struct Seg : public Type {
        int16_t m_startVertex;
        int16_t m_endVertex;
        int16_t m_angle;
        int16_t m_linedef;
        int16_t m_direction;
        int16_t m_offset;

        Seg() = default;
        Seg(Reader& reader);
        void read(Reader& reader) override;
        void print() override;
    };

    struct Subsector : public Type {
        int16_t m_numSeg;
        int16_t m_firstSeg;

        Subsector() = default;
        Subsector(Reader& reader);
        void read(Reader& reader) override;
        void print() override;
    };

    struct Node : public Type {
        int16_t m_xPartitionStart;
        int16_t m_yPartitionStart;
        int16_t m_xPartitionChange;
        int16_t m_yPartitionChange;
        std::array<std::array<int16_t, 4>, 2> m_bbox;
        std::array<int16_t, 2> m_children;

        Node() = default;
        Node(Reader& reader);
        void read(Reader& reader) override;
        void print() override;
    };

    struct Sector : public Type {
        int16_t m_floorHeight;
        int16_t m_ceilingHeight;
        std::string m_floorTextureName;
        std::string m_ceilingTextureName;
        int16_t m_lightLevel;
        int16_t m_special;
        int16_t m_tag;

        Sector() = default;
        Sector(Reader& reader);
        void read(Reader& reader) override;
        void print() override;
    };

    struct Color : public Type {
        uint8_t m_red;
        uint8_t m_green;
        uint8_t m_blue;

        Color() = default;
        Color(Reader& reader);
        void read(Reader& reader) override;
        void print() override;
    };

    struct Playpal : public Type {
        std::array<Color, 256> m_color;

        Playpal() = default;
        Playpal(Reader& reader);
        void read(Reader& reader) override;
        void print() override;
    };

    //https://doomwiki.org/wiki/Picture_format

    struct Post : public Type {
        uint8_t m_topDelta;
        std::vector<uint8_t> m_paletteIndices;

        Post() = default;
        Post(Reader& reader);
        void read(Reader& reader) override;
        void print() override;
    };

    struct Patch : public Type {
        uint16_t m_width;
        uint16_t m_height;
        int16_t m_leftOffset;
        int16_t m_topOffset;
        std::vector<std::vector<Post>> m_posts;

        Patch() = default;
        Patch(Reader& reader);
        void read(Reader& reader) override;
        void print() override;

        static bool checkValid(LumpEntry& lump, Reader& reader);
    };

    struct PatchNames : public Type {
        std::vector<std::string> m_patches;

        PatchNames() = default;
        PatchNames(Reader& reader);
        void read(Reader& reader) override;
        void print() override {};
    };

    struct MapPatch : public Type {
        uint16_t m_xOrigin;
        uint16_t m_yOrigin;
        uint16_t m_patchIndex;

        MapPatch() = default;
        MapPatch(Reader& reader);
        void read(Reader& reader) override;
        void print() override {};
    };

    struct MapTexture : public Type {
        std::string m_name;
        bool m_masked; //?
        uint16_t m_width;
        uint16_t m_height;
        std::vector<MapPatch> m_patches;

        MapTexture() = default;
        MapTexture(Reader& reader);
        void read(Reader& reader) override;
        void print() override {};
    };

    struct TextureX : public Type {
        std::unordered_map<std::string, MapTexture> m_textures;

        TextureX() = default;
        TextureX(Reader& reader);
        void read(Reader& reader) override;
        void print() override {};
    };

    struct Flat : public Type {
        std::array<uint8_t, 4096> m_paletteIndices;

        Flat() = default;
        Flat(Reader& reader);
        void read(Reader& reader) override;
        void print() override {};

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

}