#include "reader.hpp"

namespace wad {

    Reader::Reader(const std::string& path) {
        m_file = std::ifstream(path, std::ios::binary);
    }

    int32_t Reader::readInt() {
        int32_t result = 0;
        char buffer[4];

        m_file.read(buffer, 4);

        result = (static_cast<uint8_t>(buffer[0])) |
             (static_cast<uint8_t>(buffer[1]) <<  8) |
             (static_cast<uint8_t>(buffer[2]) << 16) |
             (static_cast<uint8_t>(buffer[3]) << 24);

        return result;
    }

    int16_t Reader::readShort() {
        int16_t result = 0;
        char buffer[2];

        m_file.read(buffer, 2);

        result = (static_cast<uint8_t>(buffer[0])) |
             (static_cast<uint8_t>(buffer[1]) <<  8);

        return result;
    }

    uint32_t Reader::readUInt() {
        uint32_t result = 0;
        char buffer[4];

        m_file.read(buffer, 4);

        result = (static_cast<uint8_t>(buffer[0])) |
             (static_cast<uint8_t>(buffer[1]) <<  8) |
             (static_cast<uint8_t>(buffer[2]) << 16) |
             (static_cast<uint8_t>(buffer[3]) << 24);

        return result;
    }

    uint16_t Reader::readUShort() {
        uint16_t result = 0;
        char buffer[2];

        m_file.read(buffer, 2);

        result = (static_cast<uint8_t>(buffer[0])) |
             (static_cast<uint8_t>(buffer[1]) <<  8);

        return result;
    }

    uint8_t Reader::readByte() {
        uint8_t result = 0;
        m_file.read((char*)&result, 1);
        return result;
    }

    std::vector<char> Reader::readBytes(size_t count) {
        std::vector<char> result;
        result.resize(count);
        m_file.read(result.data(), count);
        return result;
    }

    void Reader::readBytes(char* out, size_t count) {
        m_file.read(out, count);
    }

    void Reader::seek(std::streamoff offset) {
        m_file.clear();
        m_file.seekg(offset, std::ios::beg);
    }

    std::streampos Reader::position() {
        return m_file.tellg();
    }

}