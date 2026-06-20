#include "types.hpp"
#include "util.hpp"
#include "reader.hpp"

namespace wad {

Header::Header(Reader& reader) {
    read(reader);
}

void Header::read(Reader& reader) {
    m_identification = arrayToString(reader.readString<4>());
    m_numLumps = reader.readInt();
    m_directoryOffset = reader.readInt();
}

LumpEntry::LumpEntry(Reader& reader) {
    read(reader);
}

void LumpEntry::read(Reader& reader) {
    m_pos = reader.readInt();
    m_size = reader.readInt();
    m_name = arrayToString(reader.readString<8>());
}

Thing::Thing(Reader& reader) {
    read(reader);
}

void Thing::read(Reader& reader) {
    m_xPosition = reader.readShort();
    m_yPosition = reader.readShort();
    m_angle = reader.readShort();
    m_type = reader.readShort();
    m_flags = reader.readShort();
}

Linedef::Linedef(Reader& reader) {
    read(reader);
}

void Linedef::read(Reader& reader) {
    m_startVertex = reader.readUShort();
    m_endVertex = reader.readUShort();
    m_flags = reader.readShort();
    m_type = reader.readShort();
    m_sectorTag = reader.readShort();
    m_frontSidedef = reader.readUShort();
    m_backSidedef = reader.readUShort();
}

Sidedef::Sidedef(Reader& reader) {
    read(reader);
}

void Sidedef::read(Reader& reader) {
    m_xOffset = reader.readShort();
    m_yOffset = reader.readShort();
    m_upperTextureName = arrayToString(reader.readString<8>());
    m_lowerTextureName = arrayToString(reader.readString<8>());
    m_middleTextureName = arrayToString(reader.readString<8>());
    m_sectorNumber = reader.readShort();
}

Vertex::Vertex(Reader& reader) {
    read(reader);
}

void Vertex::read(Reader& reader) {
    m_xPosition = reader.readShort();
    m_yPosition = reader.readShort();
}

void Seg::readDefault(Reader& reader) {
    m_startVertex = reader.readUShort();
    m_endVertex = reader.readUShort();
    m_angle = reader.readShort();
    m_linedef = reader.readUShort();
    m_direction = reader.readShort();
    m_offset = reader.readShort();
}

void Seg::readV4(Reader& reader) {
    m_startVertex = reader.readInt();
    m_endVertex = reader.readInt();
    m_angle = reader.readUShort();
    m_linedef = reader.readUShort();
    m_direction = reader.readShort();
    m_offset = reader.readUShort();
}

void Seg::readZNode(Reader& reader) {
    m_startVertex = reader.readUInt();
    m_endVertex = reader.readUInt();
    m_linedef = reader.readUShort();
    m_direction = reader.readByte();
}

void Seg::readZNode2(Reader& reader) {
    m_startVertex = reader.readUInt();
    m_endVertex = reader.readUInt();
    m_linedef = reader.readUInt();
    m_direction = reader.readByte();
}

void Subsector::readDefault(Reader& reader) {
    m_numSeg = reader.readUShort();
    m_firstSeg = reader.readUShort();
}

void Subsector::readZNode(Reader& reader) {
    m_numSeg = reader.readUInt();
}

void Subsector::readV4(Reader& reader) {
    m_numSeg = reader.readUShort();
    m_firstSeg = reader.readUInt();
}

void Node::readDefault(Reader& reader) {
    m_xPartitionStart = reader.readShort();
    m_yPartitionStart = reader.readShort();
    m_xPartitionChange = reader.readShort();
    m_yPartitionChange = reader.readShort();

    for (int i = 0; i < 4; ++i)
        m_bbox[0][i] = reader.readShort();

    for (int i = 0; i < 4; ++i)
        m_bbox[1][i] = reader.readShort();

    m_children[0] = reader.readShort();
    m_children[1] = reader.readShort();
}

void Node::readV4(Reader& reader) {
    m_xPartitionStart = reader.readShort();
    m_yPartitionStart = reader.readShort();
    m_xPartitionChange = reader.readShort();
    m_yPartitionChange = reader.readShort();

    for (int i = 0; i < 4; ++i)
        m_bbox[0][i] = reader.readShort();

    for (int i = 0; i < 4; ++i)
        m_bbox[1][i] = reader.readShort();

    m_children[0] = reader.readInt();
    m_children[1] = reader.readInt();
}

void Node::readZNode(Reader& reader, int glnode) {
    if(glnode < 3) {
        m_xPartitionStart = reader.readShort();
        m_yPartitionStart = reader.readShort();
        m_xPartitionChange = reader.readShort();
        m_yPartitionChange = reader.readShort();
    }
    else {
        m_xPartitionStart = reader.readInt();
        m_yPartitionStart = reader.readInt();
        m_xPartitionChange = reader.readInt();
        m_yPartitionChange = reader.readInt();
    }

    for (int i = 0; i < 4; ++i)
        m_bbox[0][i] = reader.readShort();

    for (int i = 0; i < 4; ++i)
        m_bbox[1][i] = reader.readShort();

    m_children[0] = reader.readInt();
    m_children[1] = reader.readInt();
}

Sector::Sector(Reader& reader) {
    read(reader);
}

void Sector::read(Reader& reader) {
    m_floorHeight = reader.readShort();
    m_ceilingHeight = reader.readShort();
    m_floorTextureName = arrayToString(reader.readString<8>());
    m_ceilingTextureName = arrayToString(reader.readString<8>());
    m_lightLevel = reader.readShort();
    m_special = reader.readShort();
    m_tag = reader.readShort();
}

//todo blockmap

Color::Color(Reader& reader) {
    read(reader);
}

void Color::read(Reader& reader) {
    m_red = reader.readByte();
    m_green = reader.readByte();
    m_blue = reader.readByte();
}

Playpal::Playpal(Reader& reader) {
    read(reader);
}

void Playpal::read(Reader& reader) {
    for (int i = 0; i < 256; i++) {
        m_color[i].read(reader);
    }
}

Colormap::Colormap(Reader& reader) {
    read(reader);
}

void Colormap::read(Reader& reader) {
    for (int i = 0; i < 256; i++) {
        m_indices[i] = reader.readByte();
    }
}

Post::Post(Reader& reader) {
    read(reader);
}

void Post::read(Reader& reader) {
    m_topDelta = reader.readByte();
    if (m_topDelta == 0xFF)
        return;

    uint8_t len = reader.readByte();

    reader.readByte(); //unused

    m_paletteIndices.reserve(len);
    for (int i = 0; i < len; i++) {
        m_paletteIndices.push_back(reader.readByte());
    }

    reader.readByte(); //unused
}

Patch::Patch(Reader& reader) {
    read(reader);
}

void Patch::read(Reader& reader) {
    const std::streampos patchPos = reader.position();

    m_width = reader.readUShort();
    m_height = reader.readUShort();
    m_leftOffset = reader.readShort();
    m_topOffset = reader.readShort();

    m_posts.resize(m_width);

    std::vector<uint32_t> offsets;
    offsets.reserve(m_width);

    for (uint16_t i = 0; i < m_width; i++)
        offsets.push_back(reader.readUInt());

    uint16_t i = 0;

    for (uint32_t offset : offsets) {
        reader.seek(patchPos + (std::streamoff)offset);

        while (true) {
            Post post(reader);

            if (post.m_topDelta != 0xFF) {
                m_posts[i].push_back(std::move(post));
            } else
                break;
        }

        i++;
    }
}

bool Patch::checkValid(LumpEntry& lump, Reader& reader) {
    auto initialPosition = reader.position();

    if (lump.m_size <= 8) {
        reader.seek(initialPosition);
        return false;
    }

    reader.seek(lump.m_pos);

    uint16_t width = reader.readUShort();
    uint16_t height = reader.readUShort();
    int16_t leftOffset = reader.readShort();
    int16_t topOffset = reader.readShort();

    if (height <= 0 || height >= 4096 || width <= 0 || width >= 4096 || topOffset <= -2000 || topOffset >= 2000 ||
        leftOffset <= -2000 || leftOffset >= 2000) {
        reader.seek(initialPosition);
        return false;
    }

    if (lump.m_size < 8 + width * sizeof(uint32_t)) {
        reader.seek(initialPosition);
        return false;
    }

    for (uint16_t i = 0; i < width; i++) {
        uint32_t offset = reader.readUInt();

        if (offset > lump.m_size || offset < 8) {
            reader.seek(initialPosition);
            return false;
        }
    }

    int numpixels = (height + 2 + height % 2) / 2;
    int maxcolsize = sizeof(uint32_t) + (numpixels * 5) + 1;
    if (lump.m_size > (8 + (width * maxcolsize))) {
        reader.seek(initialPosition);
        return false;
    }

    reader.seek(initialPosition);
    return true;
}

PatchNames::PatchNames(Reader& reader) {
    read(reader);
}

void PatchNames::read(Reader& reader) {
    int len = reader.readInt();
    for (int i = 0; i < len; i++) {
        m_patches.push_back(arrayToString(reader.readString<8>()));
    }
}

MapPatch::MapPatch(Reader& reader) {
    read(reader);
}

void MapPatch::read(Reader& reader) {
    m_xOrigin = reader.readShort();
    m_yOrigin = reader.readShort();
    m_patchIndex = reader.readShort();
    m_stepDir = reader.readShort();
    m_colorMap = reader.readShort();
}

MapTexture::MapTexture(Reader& reader) {
    read(reader);
}

void MapTexture::read(Reader& reader) {
    m_name = arrayToString(reader.readString<8>());
    m_masked = reader.readInt();
    m_width = reader.readShort();
    m_height = reader.readShort();
    reader.readInt(); //unused

    uint16_t count = reader.readShort();
    for (uint16_t i = 0; i < count; i++) {
        m_patches.push_back(MapPatch(reader));
    }
}

TextureX::TextureX(Reader& reader) {
    read(reader);
}

void TextureX::read(Reader& reader) {
    std::streamoff beg = reader.position();

    int numTextures = reader.readInt();

    std::vector<int> offsets;
    offsets.reserve(numTextures);

    for (int i = 0; i < numTextures; i++)
        offsets.push_back(reader.readInt());

    for (int offset : offsets) {
        reader.seek(beg + offset);
        MapTexture mapTexture(reader);
        m_textures.insert({mapTexture.m_name, mapTexture});
    }
}

Flat::Flat(Reader& reader) {
    read(reader);
}

void Flat::read(Reader& reader) {
    m_paletteIndices = reader.readTypeArray<uint8_t, 4096>();
}

bool Flat::checkValid(LumpEntry& lump, Reader& reader) {
    return lump.m_size == 4096;
}

void Blockmap::read(Reader& reader, size_t lumpSize) {
    std::streamoff beg = reader.position();

    m_xOrigin = reader.readShort();
    m_yOrigin = reader.readShort();
    m_columns = reader.readShort();
    m_rows = reader.readShort();

    const size_t count = m_columns * m_rows;

    size_t subtract = 8 + count * 2;

    std::vector<uint16_t> offsets(count);
    for (size_t i = 0; i < count; i++) {
        offsets[i] = reader.readShort() - (subtract/2);
    }
    lumpSize -= subtract;

    const std::streamoff current = reader.position();
    const size_t remaining = lumpSize; // or lumpSize - consumed

    m_lumpData.resize(remaining / 2);
    reader.readBytes(reinterpret_cast<char*>(m_lumpData.data()), remaining);

    m_blocklist.resize(count);

    for (size_t i = 0; i < count; i++) {
        const int16_t* ptr = m_lumpData.data() + offsets[i];

        const int16_t* start = ptr;

        while (*ptr != -1)
            ++ptr;

        m_blocklist[i] = {start, static_cast<uint16_t>(ptr - start)};
    }
}

Switch::Switch(Reader& reader) {
    read(reader);
}

void Switch::read(Reader& reader) {
    m_name1 = arrayToString(reader.readString<9>());
    m_name2 = arrayToString(reader.readString<9>());
    m_episode = reader.readShort();
}

AnimDef::AnimDef(Reader& reader) {
    read(reader);
}

void AnimDef::read(Reader& reader) {
    m_isTexture = reader.readByte();
    m_endName = arrayToString(reader.readString<9>());
    m_startName = arrayToString(reader.readString<9>());
    m_speed = reader.readInt();
}

Sound::Sound(Reader& reader) {
    read(reader);
}

void Sound::read(Reader& reader) {
    m_format = reader.readUShort();
    m_sampleRate = reader.readUShort();
    m_sampleCount = reader.readUInt();
    // reader.seek((size_t)reader.position() + 16);
    m_samples.resize(m_sampleCount);
    reader.readBytes(reinterpret_cast<char*>(m_samples.data()), m_sampleCount);
    // reader.seek((size_t)reader.position() + 16);
}

bool Sound::checkValid(LumpEntry& lump, Reader& reader) {
    auto initialPosition = reader.position();
    if(lump.m_size <= 8) {
        reader.seek(initialPosition);
        return false;
    }

    uint16_t head, samplerate;
    uint32_t samples;
    head = reader.readUShort();
    samplerate = reader.readUShort();
    samples = reader.readUInt();

    reader.seek(initialPosition);

    return head == 3 && samples <= (lump.m_size - 8) && samples > 4 && samplerate >= 8000;
}

}