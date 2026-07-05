#include "save_deserializer.hpp"
#include "map_session.hpp"
#include "doom/game.hpp"

#include <cstring>
#include <fstream>

#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Winvalid-offsetof"

using namespace doom;

bool SaveDeserializer::deserialize(const std::filesystem::path& path) {
    if (!readFromFile(path))
        return false;

    m_game->m_map.mapStart();
    deserializeContext();
    deserializePlayers();
    m_game->m_map.mapEnd();

    return true;
}

void SaveDeserializer::deserializeContext() {
    m_game->m_compLevel = (CompLevel)readByte();
    uint8_t skill = readByte();
    m_game->m_skillInfo = &m_game->m_skillInfos[skill];
    uint8_t episode = readByte(), map = readByte();

    int boomLogicTic = read<int>(), trueLogicTic = read<int>();
    m_game->m_boomBaseTic = m_game->m_gameTic - boomLogicTic;
    m_game->m_trueBaseTic = m_game->m_gameTic - trueLogicTic;

    m_mapSession.loadMap(episode, map);
}

void SaveDeserializer::deserializePlayers() {
    for (auto& info : m_game->m_playerInfo) {
        info.m_inGame = readByte();
        if (!info.m_inGame)
            continue;
        read(info.m_class);
        read(info.m_player);
    }
}

bool SaveDeserializer::readFromFile(const std::filesystem::path& path) {
    std::ifstream stream(path, std::ios::binary);
    if (!stream.is_open())
        return false;

    m_data = std::vector<uint8_t>((std::istreambuf_iterator<char>(stream)), std::istreambuf_iterator<char>());
    m_ptr = m_data.data();
    return true;
}

uint8_t SaveDeserializer::readByte() {
    return *m_ptr++;
}

void SaveDeserializer::read(void* ptr, size_t size) {
    std::memcpy(ptr, m_ptr, size);
    m_ptr += size;
}

template <typename T> T SaveDeserializer::read() {
    T t;
    read<T>(t);
    return t;
}

template <typename T> void SaveDeserializer::read(T& t) {
    read(&t, sizeof(T));
}

void SaveDeserializer::read(doom::Player* player) {
    void* ptr = (char*)(player) + offsetof(Player, BEGIN_PLAYER_FIELDS);
    size_t size = offsetof(Player, END_PLAYER_FIELDS) - offsetof(Player, BEGIN_PLAYER_FIELDS);
    read(ptr, size);

    for (auto& psp : player->psprites) {
        if (!psp.state)
            continue;
        psp.state = &m_game->m_states[(size_t)psp.state];
    }

    // read((Mobj*)player);
}

void SaveDeserializer::read(doom::Mobj* mobj) {
    void* ptr = (char*)(mobj) + offsetof(Mobj, BEGIN_MOBJ_FIELDS);
    size_t size = offsetof(Mobj, END_MOBJ_FIELDS) - offsetof(Mobj, BEGIN_MOBJ_FIELDS);
    read(ptr, size);

    mobj->state = &m_game->m_states[(size_t)mobj->state];
    mobj->bprev = nullptr;
    mobj->bnext = nullptr;
    mobj->info = &m_game->m_mobjInfo[mobj->type];
    mobj->linkFromPosition();
    mobj->bprev = nullptr;
    mobj->bnext = nullptr;

    mobj->target = nullptr;
    mobj->tracer = nullptr;
    mobj->lastenemy = nullptr;
    mobj->special1.m = nullptr;
    mobj->special2.m = nullptr;

    int64_t playerId = (int64_t)mobj->player;
    if(playerId > -1) {
        mobj->player = m_game->m_playerInfo[playerId].m_player;
    }
}

#pragma GCC diagnostic pop