#pragma once

#include <cstdint>
#include <filesystem>
#include <vector>

namespace doom {
class Game;
class Player;
class Mobj;
}

class MapSession;

class SaveDeserializer {
public:
    SaveDeserializer(MapSession& mapSession, doom::Game* game) : m_game(game), m_mapSession(mapSession) {}

    bool deserialize(const std::filesystem::path& path);

private:
    void deserializeContext();
    void deserializePlayers();

    bool readFromFile(const std::filesystem::path& path);

    uint8_t readByte();
    void read(void* ptr, size_t size);
    template<typename T> T read();
    template<typename T> void read(T& t);

    void read(doom::Player* player);
    void read(doom::Mobj* mobj);

private:
    std::vector<uint8_t> m_data;
    uint8_t* m_ptr = nullptr;

    MapSession& m_mapSession;
    doom::Game* m_game = nullptr;
};