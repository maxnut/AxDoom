#include "message_manager.hpp"
#include "doom/game.hpp"

namespace doom {

constexpr int MESSAGE_LIFETIME = 140;

void MessageManager::queueMessage(std::string_view text, Message::Priority priority) {
    auto* current = m_messages.empty() ? nullptr : &m_messages.front();
    if (current) {
        if (current->m_priority > priority) {
            return;
        } else if (current->m_priority < priority) {
            m_messages.clear();
        } else if (priority == Message::normal) {
            current->m_msg = text;
            current->m_tics = MESSAGE_LIFETIME;
            return;
        }
    }

    m_messages.emplace_back(std::string(text), priority, MESSAGE_LIFETIME);
}

const Message* MessageManager::getCurrentMessage() {
    if (m_messages.empty()) return nullptr;
    return &m_messages.front();
}

void MessageManager::addMessage(std::string_view text) {
    queueMessage(text, Message::normal);
}

void MessageManager::addPlayerMessage(std::string_view text, Player* player) {
    if (player == m_game->m_playerInfo[m_game->m_displayPlayer].m_player) {
        queueMessage(text, Message::normal);
    }
}

void MessageManager::tick() {
    if (m_messages.empty()) return;
    Message& current = m_messages.front();

    current.m_tics--;
    if (current.m_tics <= 0) {
        m_messages.pop_front();
    }
}

}