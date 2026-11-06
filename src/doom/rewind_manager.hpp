#pragma once

#include "ticcmd.hpp"
#include "events.hpp"

namespace doom {

struct Snapshot {
    std::vector<std::byte> m_saveData;
    std::vector<TicCmd> m_tics;
    size_t m_levelTime = 0;
    size_t m_gameTic = 0;
    size_t m_demoProgress = 0;
};

class RewindManager {
public:
    RewindManager(Game* game);

    void saveTic(const TicCmd& tic);
    void rewind(size_t frames);
    void resetTimeout() { m_timeout = false; }
    bool isRewinding() const { return m_rewinding; }

private:
    Snapshot& makeSnapshot();

private:
    std::vector<Snapshot> m_snapshots;
    bool m_timeout = false;
    bool m_rewinding = false;
    bool m_forceSnapshot = false;
    std::vector<Subscription> m_subscriptions;

    Game* m_game = nullptr;
};

}