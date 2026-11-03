#pragma once

#include "ticcmd.hpp"

namespace doom {

struct Snapshot {
    std::vector<std::byte> m_saveData;
    std::vector<TicCmd> m_tics;
    size_t m_levelTime = 0;
    size_t m_gameTic = 0;
};

class RewindManager {
public:
    RewindManager(Game* game)
        : m_game(game) {}

    void saveTic(const TicCmd& tic);
    void rewind(size_t frames);
    void resetTimeout() { m_timeout = false; }

private:
    Snapshot& makeSnapshot();

private:
    std::vector<Snapshot> m_snapshots;
    bool m_timeout = false;

    Game* m_game = nullptr;
};

}