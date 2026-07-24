#pragma once

#include "doom/sounds.hpp"
#include "wm_types.hpp"

#include <limits>

class EventBase {
public:
    virtual ~EventBase() = default;

    virtual void unsubscribe(uint64_t id) = 0;
};

class Subscription {
public:
    Subscription() = default;
    Subscription(EventBase* event, uint64_t id)
        : m_event(event)
        , m_id(id) {}

    void unsubscribe() { m_event->unsubscribe(m_id); }

    uint64_t getID() const { return m_id; }
    bool valid() const { return m_event && m_id != std::numeric_limits<uint64_t>::max(); }

private:
    EventBase* m_event = nullptr;
    uint64_t m_id = std::numeric_limits<uint64_t>::max();
};

template <typename Signature> class Event;

template <typename Ret, typename... Args> class Event<Ret(Args...)> : public EventBase {
public:
    using Callback = std::function<Ret(Args...)>;

    Subscription subscribe(Callback cb) {
        const uint64_t id = m_nextId++;
        m_callbacks.emplace(id, std::move(cb));

        return Subscription(this, id);
    }

    void unsubscribe(uint64_t id) override { m_callbacks.erase(id); }

    void clear() { m_callbacks.clear(); }

    void invoke(Args... args) {
        for (auto& [_, cb] : m_callbacks) cb(args...);
    }

    void operator()(Args... args) { invoke(args...); }

    bool empty() const { return m_callbacks.empty(); }

    size_t listenerCount() const { return m_callbacks.size(); }

private:
    ankerl::unordered_dense::map<uint64_t, Callback> m_callbacks;
    uint64_t m_nextId = 1;
};

namespace doom {
class Mobj;
}

namespace events {

inline Event<void(const Sound& sound, float volume, float pitch, float pan, bool loop)> playSound;
inline Event<void(const Sound& sound)> stopSound;
inline Event<void(std::span<char> songData, bool looping)> playSong;
inline Event<void()> stopSong;
inline Event<void()> pauseSong;
inline Event<void()> resumeSong;
inline Event<void()> mapLoaded;
inline Event<void(doom::Mobj*)> mobjAdded;
inline Event<void(doom::Mobj*)> mobjRemoved;

}