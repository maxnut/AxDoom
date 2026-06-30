#pragma once

namespace doom {
    
class Game;

class CheatsManager {
public:
    CheatsManager(Game* game) : m_game(game) {}

    void massacre();
    void keys();
    void fullAmmo();
    void kfa();
    void noclip();

private:
    Game* m_game = nullptr;
};

}