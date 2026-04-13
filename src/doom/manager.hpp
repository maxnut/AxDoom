#pragma once

class DoomGame;

class Manager {
public:
    Manager(DoomGame& game) : m_game(game) {}

    virtual void tick() = 0;

protected:
    DoomGame& m_game;
};