#pragma once

#include <cstdint>
#include <filesystem>
#include <vector>

namespace doom {
class Game;
class Player;
class Mobj;
}

class SaveSerializer {
public:
    SaveSerializer(doom::Game* game) : m_game(game) {}

    bool serialize(const std::filesystem::path& path);

private:
    void serializeContext();
    void serializePlayers();

    bool writeToFile(const std::filesystem::path& path);

    void writeByte(uint8_t byte);
    void write(void* ptr, size_t size);
    template<typename T> void write(T& t);

    void write(doom::Player* player);
    void write(doom::Mobj* mobj);

private:
    std::vector<uint8_t> m_data;

    doom::Game* m_game = nullptr;
};