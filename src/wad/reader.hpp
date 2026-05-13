#pragma once

#include <cstdint>
#include <fstream>
#include <string>
#include <vector>

namespace wad {

    class Reader {
    public:
        Reader() = default;
        Reader(const std::string& path);

        int32_t readInt();
        int16_t readShort();

        uint32_t readUInt();
        uint16_t readUShort();
        uint8_t readByte();
        std::vector<char> readBytes(size_t count);
        void readBytes(char* out, size_t count);

        template<std::size_t N>
        std::array<char, N> readString() {
            std::array<char, N> result;
            readBytes(result.data(), N);
            return result;
        }

        template<class T, std::size_t N>
        std::array<T, N> readTypeArray() {
            std::array<T, N> result;

            m_file.read((char*)result.data(), N * sizeof(T));

            return result;
        }

        void seek(std::streamoff offset);
        std::streampos position();

    private:
        std::ifstream m_file;
    };

}