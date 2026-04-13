#include "play_manager.hpp"

void PlayManager::tick() {
    runThinkers();
    m_levelTime++;
}

void PlayManager::runThinkers() {
    for(auto& thinker : m_thinkers) {
        if(thinker->isMarkedForDeletion()) continue;
        thinker->think();
    }

    cleanThinkers();
}

void PlayManager::cleanThinkers() {
    std::erase_if(m_thinkers, [](auto& t){ return t->isMarkedForDeletion(); });
}