#pragma once

#include "music_player.hpp"
#include "raudio/external/miniaudio.h"

#include <memory>
#include <mutex>
#include <vector>

namespace doom {

class MusicManager {
public:
    MusicManager();
    ~MusicManager();

    void playSong(int looping);
    void pauseSong();
    void resumeSong();
    void stopSong();
    bool registerSong(const void* data, size_t len);
    void unregisterSong();

private:
    bool registerSongEx(const void* data, size_t len, bool trymus2mid);
    void render(void* data, size_t len);

    static void dataCallback(ma_device* pDevice, void* pOutput, const void* pInput, ma_uint32 frameCount);

private:
    std::mutex m_mutex;
    ma_device m_maDevice;
    void* m_mus2midData = nullptr;
    MusicPlayer* m_currentPlayer = nullptr;
    SongHandle m_currentSong = nullptr;
    std::vector<std::unique_ptr<MusicPlayer>> m_musicPlayers;
};

}