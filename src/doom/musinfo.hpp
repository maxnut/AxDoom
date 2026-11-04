#pragma once

#include "doom/mobj.hpp"

namespace doom {

#define TIDNUM(x) ((int)(x->iden_nums & 0xFFFF))		// thing identifier

constexpr size_t MAX_MUS_ENTRIES = 65;

class Game;

struct MusInfo {
    static MusInfo parse(Game* game, const std::string& mapid);

    Mobj* mapthing = nullptr;
    Mobj* lastmapthing = nullptr;
    int tics = 0;
    std::string current_item;
    std::array<std::string, MAX_MUS_ENTRIES> items{};
};

class MusicSource : public Mobj {
public:
    MusicSource(Game* game)
        : Mobj(game) {}

    void think() override;
};

}