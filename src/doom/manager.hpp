#pragma once

namespace doom {

class Game;

class Manager {
public:
    Manager(Game* game) : m_game(game) {}

    virtual void tick() {};

protected:
    Game* m_game;
};

}