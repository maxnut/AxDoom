#include "reader.hpp"

namespace wad {

int32_t Reader::readInt() {
    char buffer[4];
    m_stream.read(buffer, 4);

    return
        (static_cast<uint8_t>(buffer[0])) |
        (static_cast<uint8_t>(buffer[1]) << 8) |
        (static_cast<uint8_t>(buffer[2]) << 16) |
        (static_cast<uint8_t>(buffer[3]) << 24);
}

int16_t Reader::readShort() {
    char buffer[2];
    m_stream.read(buffer, 2);

    return
        (static_cast<uint8_t>(buffer[0])) |
        (static_cast<uint8_t>(buffer[1]) << 8);
}

uint32_t Reader::readUInt() {
    char buffer[4];
    m_stream.read(buffer, 4);

    return
        (static_cast<uint8_t>(buffer[0])) |
        (static_cast<uint8_t>(buffer[1]) << 8) |
        (static_cast<uint8_t>(buffer[2]) << 16) |
        (static_cast<uint8_t>(buffer[3]) << 24);
}

uint16_t Reader::readUShort() {
    char buffer[2];
    m_stream.read(buffer, 2);

    return
        (static_cast<uint8_t>(buffer[0])) |
        (static_cast<uint8_t>(buffer[1]) << 8);
}

uint8_t Reader::readByte() {
    uint8_t result = 0;
    m_stream.read(reinterpret_cast<char*>(&result), 1);
    return result;
}

std::vector<char> Reader::readBytes(size_t count) {
    std::vector<char> result(count);
    m_stream.read(result.data(), count);
    return result;
}

void Reader::readBytes(char* out, size_t count) {
    m_stream.read(out, count);
}

void Reader::seek(std::streamoff offset, std::ios::seekdir dir) {
    m_stream.clear();
    m_stream.seekg(offset, dir);
}

std::streampos Reader::position() {
    return m_stream.tellg();
}

}