#pragma once

#include "ankerl/unordered_dense.h"
#include "doom/mobj.hpp"
#include <cstdint>
#include <filesystem>
#include <vector>

class SaveSerializer {
public:
    SaveSerializer(doom::Game* game) : m_game(game) {}

    bool serialize(const std::filesystem::path& path);

private:
    void serializeContext();
    void serializePlayerInfo();
    void serializeWorld();
    void serializeThinkers();
    void serializeBlocklinks();
    void serializeThinkerSubclass(doom::ThinkerClass tclass);
    void serializeSecNodes();

    bool writeToFile(const std::filesystem::path& path);

    void writeByte(uint8_t byte);
    void write(void* ptr, size_t size);
    template<typename T> void write(T& t);
    template<typename T> void writeCopy(T t);

    void write(doom::Player* player);
    void write(doom::Mobj* mobj);
    void write(LumpTexture& lumpTexture);

    doom::MobjHandle replaceMobjWithIndex(doom::MobjHandle& mobj);

private:
    std::vector<uint8_t> m_data;
    ankerl::unordered_dense::map<doom::Mobj*, int64_t> m_mobjIndices;

    doom::Game* m_game = nullptr;
};