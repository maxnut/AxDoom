#pragma once

#include "doom/save.hpp"
#include <list>
namespace doom {

enum ThinkerClass {
    th_delete,
    th_misc,
    th_friends,
    th_enemies,
    NUMTHCLASS,
    th_all = NUMTHCLASS, /* For P_NextThinker, indicates "any class" */
    th_null // only initial value
};

class Game;

class Thinker : public std::enable_shared_from_this<Thinker> {
public:
    Thinker(Game* game)
        : m_game(game) {}
    virtual ~Thinker() = default;

    virtual void think() = 0;

    void setClass(ThinkerClass tclass) { m_class = tclass; }

    void markForDeletion() { m_deleted = true; }
    bool isMarkedForDeletion() const { return m_deleted; }
    ThinkerClass getClass() const { return m_class; }
    Game* getGame() const { return m_game; }

public:
    std::list<std::shared_ptr<Thinker>>::iterator allIt{}, classIt{};

    T_BEGIN(Thinker);

protected:
    bool m_deleted = false;
    ThinkerClass m_class = th_null;

public:
    T_END(Thinker);

protected:
    Game* m_game = nullptr;
};

}