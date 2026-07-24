#pragma once

#include <deque>

namespace doom {

class Player;
class Game;

struct Message {
    enum Priority { alert, normal };

    std::string_view m_msg;
    Priority m_priority = normal;
    int m_tics = 0;
};

class MessageManager {
public:
    MessageManager(Game* game) : m_game(game) {}

    void tick();

    void queueMessage(std::string_view text, Message::Priority priority);
    const Message* getCurrentMessage();

    void addMessage(std::string_view text);
    void addPlayerMessage(std::string_view text, Player* player);

private:
    std::deque<Message> m_messages;

    Game* m_game = nullptr;
};

}