#include "save_serializer.hpp"
#include "doom/game.hpp"

#include <filesystem>
#include <fstream>

#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Winvalid-offsetof"

using namespace doom;

bool SaveSerializer::serialize(const std::filesystem::path& path) {
    serializeContext();
    serializePlayers();

    return writeToFile(path);
}

void SaveSerializer::serializeContext() {
    writeByte(m_game->m_compLevel);
    writeByte(m_game->m_skillInfo - m_game->m_skillInfos.data());
    writeByte(m_game->m_map.m_episode);
    writeByte(m_game->m_map.m_mapNum);
    int tmp = m_game->boomLogicTic();
    write(tmp);
    tmp = m_game->trueLogicTic();
    write(tmp);
}

void SaveSerializer::serializePlayers() {
    for (auto& info : m_game->m_playerInfo) {
        writeByte(info.m_inGame);
        if (!info.m_inGame)
            continue;
        write(info.m_class);
        write(info.m_player);
    }
}

bool SaveSerializer::writeToFile(const std::filesystem::path& path) {
    std::ofstream file(path, std::ios::binary);
    if (!file)
        return false;

    file.write((const char*)m_data.data(), m_data.size());
    return file.good();
}

void SaveSerializer::writeByte(uint8_t byte) {
    m_data.push_back(byte);
}

void SaveSerializer::write(void* ptr, size_t size) {
    uint8_t* bytes = (uint8_t*)ptr;
    m_data.insert(m_data.end(), bytes, bytes + size);
}

template <typename T> void SaveSerializer::write(T& t) {
    static_assert(std::is_trivially_copyable_v<T>, "trivially copyable type required.");
    write(&t, sizeof(T));
}

#define PLAYER_OFFSET(x) (offsetof(Player, x) - offsetof(Player, BEGIN_PLAYER_FIELDS))
#define MOBJ_OFFSET(x) (offsetof(Mobj, x) - offsetof(Mobj, BEGIN_MOBJ_FIELDS))

void SaveSerializer::write(Player* player) {
    void* ptr = (char*)(player) + offsetof(Player, BEGIN_PLAYER_FIELDS);
    size_t size = offsetof(Player, END_PLAYER_FIELDS) - offsetof(Player, BEGIN_PLAYER_FIELDS);
    size_t now = m_data.size();

    write(ptr, size);

    std::array<PspDef, NUMPSPRITES>* psprites =
        (std::array<PspDef, NUMPSPRITES>*)(m_data.data() + now + PLAYER_OFFSET(psprites));

    for (auto& psp : *psprites) {
        if (!psp.state)
            continue;
        psp.state = (State*)(psp.state - m_game->m_states.data());
    }

    // write((Mobj*)player);
}

void SaveSerializer::write(Mobj* mobj) {
    void* ptr = (char*)(mobj) + offsetof(Mobj, BEGIN_MOBJ_FIELDS);
    size_t size = offsetof(Mobj, END_MOBJ_FIELDS) - offsetof(Mobj, BEGIN_MOBJ_FIELDS);
    size_t now = m_data.size();

    write(ptr, size);

    State** state = (State**)(m_data.data() + now + MOBJ_OFFSET(state));
    *state = (State*)(*state - m_game->m_states.data());

    Player** player = (Player**)(m_data.data() + now + MOBJ_OFFSET(player));
    if (*player) {
        *player = (Player*)((int64_t)m_game->getPlayerID(*player));
    }
}

#pragma GCC diagnostic pop