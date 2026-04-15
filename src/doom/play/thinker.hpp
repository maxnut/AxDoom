#pragma once

class Game;

class Thinker {
public:
    Thinker(Game& game) : m_game(game) {}
    virtual ~Thinker() = default;

    virtual void think() = 0;

    void markForDeletion() { m_deleted = true; }
    bool isMarkedForDeletion() const { return m_deleted; }

protected:
    bool m_deleted = false;

    Game& m_game;
};