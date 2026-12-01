#include "rewind_manager.hpp"
#include "events.hpp"
#include "save_deserializer.hpp"
#include "save_serializer.hpp"
#include "settings.hpp"
#include "doom/game.hpp"

#include <chrono>

using Clock = std::chrono::steady_clock;
using TimePoint = std::chrono::steady_clock::time_point;

class VectorStreamBuf : public std::streambuf {
public:
    explicit VectorStreamBuf(std::vector<std::byte>& buffer)
        : m_buffer(buffer) {
        setg(nullptr, nullptr, nullptr);
        setp(nullptr, nullptr);
    }

protected:
    std::streamsize xsputn(const char* s, std::streamsize count) override {
        if (count <= 0) return 0;

        const auto oldSize = m_buffer.size();
        const auto newSize = oldSize + static_cast<size_t>(count);

        const auto n = static_cast<size_t>(count);

        if (n > m_buffer.max_size() - oldSize) return 0;

        m_buffer.resize(newSize);
        std::memcpy(m_buffer.data() + oldSize, s, count);

        return count;
    }

    int_type overflow(int_type ch) override {
        if (traits_type::eq_int_type(ch, traits_type::eof())) return traits_type::not_eof(ch);

        const auto byte = static_cast<std::byte>(static_cast<unsigned char>(traits_type::to_char_type(ch)));

        m_buffer.push_back(byte);
        return ch;
    }

    std::streamsize xsgetn(char* s, std::streamsize count) override {
        if (count <= 0 || m_readPos >= m_buffer.size()) return 0;

        const auto available = m_buffer.size() - m_readPos;
        const auto toRead = std::min(static_cast<size_t>(count), available);

        if (toRead > 0) {
            std::memcpy(s, m_buffer.data() + m_readPos, toRead);
            m_readPos += toRead;
        }

        return static_cast<std::streamsize>(toRead);
    }

    int_type underflow() override {
        if (m_readPos >= m_buffer.size()) return traits_type::eof();

        return traits_type::to_int_type(static_cast<unsigned char>(m_buffer[m_readPos]));
    }

    int_type uflow() override {
        const auto ch = underflow();

        if (!traits_type::eq_int_type(ch, traits_type::eof())) ++m_readPos;

        return ch;
    }

private:
    std::vector<std::byte>& m_buffer;
    size_t m_readPos = 0;
};

class VectorOutputStream : public std::ostream {
public:
    explicit VectorOutputStream(std::vector<std::byte>& buffer)
        : std::ostream(&m_buf)
        , m_buf(buffer) {}

private:
    VectorStreamBuf m_buf;
};

class VectorInputStream : public std::istream {
public:
    explicit VectorInputStream(std::vector<std::byte>& buffer)
        : std::istream(&m_buf)
        , m_buf(buffer) {}

private:
    VectorStreamBuf m_buf;
};

namespace doom {

RewindManager::RewindManager(Game* game)
    : m_game(game) {
    m_subscriptions.push_back(events::mapLoaded.subscribe([&]() {
        if (m_rewinding) return;
        resetTimeout();
        m_forceSnapshot = true;
    }));

    m_subscriptions.push_back(events::cheatActivated.subscribe([&](const doom::CheatSequence&) {
        if (m_rewinding || m_timeout) return;
        m_forceSnapshot = true;
    }));

    m_subscriptions.push_back(settings::addCallback("rewind.enabled", [&]() {
        bool enabled = settings::get("rewind.enabled", true);
        if (!enabled) m_snapshots.clear();
    }));
}

void RewindManager::saveTic(const TicCmd& tic) {
    if (m_timeout || !settings::get("rewind.enabled", true)) return;

    const size_t ticsPerSnapshot = std::max(1, settings::get("rewind.tics_per_snapshot", 350));
    const size_t maxSnapshots = std::max(1, settings::get("rewind.max_snapshots", 20));

    if (m_snapshots.empty() || m_snapshots.back().m_tics.size() >= ticsPerSnapshot || m_forceSnapshot) {
        if (m_snapshots.size() >= maxSnapshots) m_snapshots.erase(m_snapshots.begin());
        makeSnapshot();
        m_forceSnapshot = false;
        if (m_timeout) return;
    }

    m_snapshots.back().m_tics.push_back(tic);
}

void RewindManager::rewind(size_t frames) {
    if (frames == 0 || m_snapshots.empty() || m_timeout || !settings::get("rewind.enabled", true)) return;

    Snapshot* target = nullptr;

    size_t to = 0;

    for (auto it = m_snapshots.rbegin(); it != m_snapshots.rend(); ++it) {
        const size_t count = it->m_tics.size();

        if (frames <= count) {
            target = &*it;
            to = count - frames;
            break;
        }

        frames -= count;
    }

    if (!target && m_snapshots.size() == 1) {
        target = m_snapshots.data();
        to = 0;
    }

    if (!target) return;

    m_rewinding = true;

    VectorInputStream istream(target->m_saveData);

    events::preLoad.invoke();
    SaveDeserializer deserializer(m_game);
    deserializer.deserialize(istream);
    events::postLoad.invoke();

    m_game->m_demoManager.resetRecording(target->m_demoProgress);

    for (size_t i = 0; i < to; i++) {
        m_game->m_rewindCmd = &target->m_tics.at(i);
        m_game->tick(false);
        events::rewindTick();
    }
    m_game->m_rewindCmd = nullptr;

    target->m_tics.erase(target->m_tics.begin() + to, target->m_tics.end());
    size_t del = target->m_gameTic;
    target = nullptr;
    std::erase_if(m_snapshots, [del](auto& sn) { return sn.m_gameTic > del; });

    m_rewinding = false;
}

Snapshot& RewindManager::makeSnapshot() {
    const TimePoint begin = Clock::now();

    Snapshot& sn = m_snapshots.emplace_back();
    sn.m_levelTime = m_game->m_playManager.m_levelTime;
    sn.m_gameTic = m_game->m_gameTic;
    sn.m_demoProgress = m_game->m_demoManager.recordedSoFar();

    VectorOutputStream ostream(sn.m_saveData);
    SaveSerializer serializer(m_game);
    serializer.serialize(ostream);

    const TimePoint end = Clock::now();

    const auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(end - begin).count();

    if (elapsed >= settings::get("rewind.timeout", 250)) {
        m_timeout = true;
        m_snapshots.clear();
        m_game->m_messageManager.addMessage("Slow key framing: rewind disabled");
    }

    return sn;
}
}