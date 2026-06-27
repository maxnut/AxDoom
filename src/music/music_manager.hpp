#pragma once

#include "ankerl/unordered_dense.h"
#include "doom/sounds.hpp"
#include "music_player.hpp"
#include "raudio/external/miniaudio.h"
#include "settings.hpp"

#include <memory>
#include <mutex>
#include <span>
#include <vector>

class MusicManager {
public:
    MusicManager(std::span<doom::MusicInfo> musicInfo, SettingsManager& settings);
    ~MusicManager();

    void playSong(int episode, int map, bool looping = true, bool heretic = false);
    void playSong(doom::MusicEnum music, bool looping = true);
    void playSong(bool looping = true);
    void pauseSong();
    void resumeSong();
    void stopSong();
    void stopSongIfPlaying(int episode, int map, bool heretic = false);
    void stopSongIfPlaying(doom::MusicEnum music);
    void registerSong(const void* data, size_t len);
    void unregisterSong();

private:
    void registerSongEx(const void* data, size_t len, bool trymus2mid);
    void render(void* data, size_t len);
    doom::MusicEnum mapMusic(int episode, int map, bool heretic = false);

    static void dataCallback(ma_device* pDevice, void* pOutput, const void* pInput, ma_uint32 frameCount);

private:
    std::mutex m_mutex;
    ma_device m_maDevice;
    void* m_mus2midData = nullptr;
    MusicPlayer* m_currentPlayer = nullptr;
    std::vector<std::unique_ptr<MusicPlayer>> m_musicPlayers;
    std::span<doom::MusicInfo> m_musicInfo;
    doom::MusicEnum m_playing = doom::mus_None;
    SettingsManager& m_settings;
};