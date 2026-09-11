#pragma once

namespace wad {

class Reader {
public:
    Reader(std::istream& stream)
        : m_stream(stream) {
        m_stream.seekg(0, std::ios::beg);
    }

    Reader(const std::string& path)
        : m_ownedFile(std::make_unique<std::ifstream>(path, std::ios::binary))
        , m_stream(*m_ownedFile) {
        m_stream.seekg(0, std::ios::beg);
    }

    int32_t readInt();
    int16_t readShort();

    uint32_t readUInt();
    uint16_t readUShort();
    uint8_t readByte();

    std::vector<char> readBytes(size_t count);
    void readBytes(char* out, size_t count);

    template <std::size_t N> std::array<char, N> readString() {
        std::array<char, N> result;
        readBytes(result.data(), N);
        return result;
    }

    template <class T, std::size_t N> std::array<T, N> readTypeArray() {
        std::array<T, N> result;

        m_stream.read(reinterpret_cast<char*>(result.data()), N * sizeof(T));

        return result;
    }

    void seek(std::streamoff offset, std::ios::seekdir dir = std::ios::beg);
    std::streampos position();

private:
    std::unique_ptr<std::ifstream> m_ownedFile;
    std::istream& m_stream;
};

}