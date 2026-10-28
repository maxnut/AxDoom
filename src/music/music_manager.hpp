#pragma once

#include "doom/sounds.hpp"
#include "events.hpp"
#include "music_player.hpp"
#include "raudio/external/miniaudio.h"

#include <mutex>

class MusicManager {
public:
    MusicManager();
    ~MusicManager();

    void playSong(bool looping = true);
    void pauseSong();
    void resumeSong();
    void stopSong();
    void unregisterSong();

    bool registerSong(std::span<char> data);

private:
    bool registerSongEx(std::span<char> data, bool trymus2mid);
    void render(void* data, size_t len);
    doom::MusicEnum mapMusic(int episode, int map, bool heretic = false);

    static void dataCallback(ma_device* pDevice, void* pOutput, const void* pInput, ma_uint32 frameCount);

private:
    std::mutex m_mutex;
    ma_device m_maDevice;
    void* m_mus2midData = nullptr;
    MusicPlayer* m_currentPlayer = nullptr;
    std::vector<std::unique_ptr<MusicPlayer>> m_musicPlayers;
    std::vector<Subscription> m_subscriptions;
};