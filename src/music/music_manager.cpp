#include "music_manager.hpp"
#include "fluidsynth_player.hpp"
#include "memio.h"
#include "mus2mid.h"
#include <array>
#include <cstring>
#include <memory>

using namespace doom;

void MusicManager::dataCallback(ma_device* pDevice, void* pOutput, const void* pInput, ma_uint32 frameCount) {
    MusicManager* manager = (MusicManager*)pDevice->pUserData;
    manager->render(pOutput, frameCount);
}

MusicManager::MusicManager(std::span<MusicInfo> musicInfo, SettingsManager& settings)
    : m_musicInfo(musicInfo), m_settings(settings) {
    m_musicPlayers.push_back(std::make_unique<FluidSynthPlayer>());
    m_currentPlayer = m_musicPlayers[0].get();
    m_currentPlayer->init(44100);
    ma_device_config config = ma_device_config_init(ma_device_type_playback);

    config.playback.format = ma_format_s16;
    config.playback.channels = 2;
    config.sampleRate = 44100;
    config.dataCallback = &MusicManager::dataCallback;
    config.pUserData = this;

    if (ma_device_init(nullptr, &config, &m_maDevice) != MA_SUCCESS)
        return;

    ma_device_start(&m_maDevice);

    settings.addCallback("music.volume", [&]() {
        m_mutex.lock();
        m_currentPlayer->setVolume(m_settings.get<float>("music.volume", 8.f));
        m_mutex.unlock();
    });
}

MusicManager::~MusicManager() {
    ma_device_uninit(&m_maDevice);

    if (m_currentPlayer) {
        m_currentPlayer->stop();
        m_currentPlayer->unregisterSong();
    }
}

static inline int wrap(int i, int w) {
    while (i < 0)
        i += w;

    return i % w;
}

MusicEnum MusicManager::mapMusic(int episode, int map, bool heretic) {
    MusicEnum ret = mus_None;

    if (WadManager::get()->getGameMode() == commercial)
        ret = (MusicEnum)(mus_runnin + wrap(map - 1, DOOM_MUSINFO - mus_runnin));
    else {
        static const int spmus[] = {
            mus_e3m4, mus_e3m2, mus_e3m3, mus_e1m5, mus_e2m7, mus_e2m4, mus_e2m6, mus_e2m5, mus_e1m9};

        if (heretic)
            ret =
                (MusicEnum)(heretic_mus_e1m1 + wrap((episode - 1) * 9 + map - 1, HERETIC_NUMMUSIC - heretic_mus_e1m1));
        else if (episode < 4)
            ret = (MusicEnum)(mus_e1m1 + wrap((episode - 1) * 9 + map - 1, mus_runnin - mus_e1m1));
        else
            ret = (MusicEnum)(spmus[wrap(map - 1, 9)]);
    }
    return ret;
}

void MusicManager::playSong(int episode, int map, bool looping, bool heretic) {
    playSong(mapMusic(episode, map, heretic), looping);
}

void MusicManager::playSong(MusicEnum song, bool looping) {
    stopSong();

    if (song == mus_None || song == m_playing)
        return;

    m_playing = song;

    auto& info = m_musicInfo[song];
    std::string name = "D_" + std::string(info.name);
    std::string nameUpper = name;
    std::transform(name.begin(), name.end(), nameUpper.begin(), ::toupper);
    info.data = WadManager::get()->getLumpData(nameUpper);
    if (info.data.empty())
        return;

    registerSong(info.data.data(), info.data.size());
    playSong(true);
}

void MusicManager::playSong(bool looping) {
    m_mutex.lock();
    m_currentPlayer->play(looping);
    m_currentPlayer->setVolume(m_settings.get<float>("music.volume", 8.f));
    m_mutex.unlock();
}

void MusicManager::pauseSong() {
    m_mutex.lock();
    m_currentPlayer->pause();
    m_mutex.unlock();
}

void MusicManager::resumeSong() {
    m_mutex.lock();
    m_currentPlayer->resume();
    m_mutex.unlock();
}

void MusicManager::stopSong() {
    m_mutex.lock();
    m_currentPlayer->stop();
    m_mutex.unlock();
    m_playing = doom::mus_None;
}

void MusicManager::stopSongIfPlaying(int episode, int map, bool heretic) {
    stopSongIfPlaying(mapMusic(episode, map, heretic));
}

void MusicManager::stopSongIfPlaying(MusicEnum music) {
    if (m_playing == music) {
        stopSong();
    }
}

void MusicManager::unregisterSong() {
    m_mutex.lock();
    m_currentPlayer->unregisterSong();
    if (m_mus2midData) {
        std::free(m_mus2midData);
        m_mus2midData = nullptr;
    }
    m_mutex.unlock();
}

void MusicManager::registerSong(const void* data, size_t len) {
    registerSongEx(data, len, true);
}

void MusicManager::registerSongEx(const void* data, size_t len, bool trymus2mid) {
    int i, j;

    MEMFILE* instream;
    MEMFILE* outstream;
    void* outbuf;
    size_t outbuf_len;
    int result;

    std::array<const char*, 1> music_player_order{"fluidsynth midi player"};

    // e6y: new logic by me
    // Now you can hear title music in deca.wad
    // http://www.doomworld.com/idgames/index.php?id=8808
    // Ability to use mp3 and ogg as inwad lump

    if (len > 4 && std::memcmp(data, "MUS", 3) != 0) {
        // The header has no MUS signature
        // Let's try to load this song directly

        // go through music players in order
        int found = 0;

        for (j = 0; j < m_musicPlayers.size(); j++) {
            found = 0;
            for (i = 0; i < m_musicPlayers.size(); i++) {
                if (std::strcmp(m_musicPlayers[i]->getName(), music_player_order[j]) == 0) {
                    found = 1;
                    // if (music_player_was_init[i]) {
                    if (m_musicPlayers[i]->registerSong(data, len)) {
                        m_mutex.lock();
                        m_currentPlayer = m_musicPlayers[i].get();
                        m_mutex.unlock();
                        // lprintf(LO_DEBUG, "RegisterSongEx: Using player %s\n", music_players[i]->name());
                        return;
                    }
                    // } else
                    //     lprintf(LO_DEBUG,
                    //             "RegisterSongEx: Music player %s on preferred list but it failed to init\n",
                    //             music_players[i]->name());
                }
            }
            // if (!found)
            //     lprintf(LO_DEBUG,
            //             "RegisterSongEx: Couldn't find preferred music player %s in list\n  (typo or support not "
            //             "included at compile time)\n",
            //             music_player_order[j]);
        }
        // load failed
    }

    // load failed? try mus2mid
    if (len > 4 && trymus2mid) {
        instream = mem_fopen_read(data, len);
        outstream = mem_fopen_write();

        // e6y: from chocolate-doom
        // New mus -> mid conversion code thanks to Ben Ryves <benryves@benryves.com>
        // This plays back a lot of music closer to Vanilla Doom - eg. tnt.wad map02
        result = mus2mid(instream, outstream);
        if (result != 0) {
            size_t muslen = len;
            const unsigned char* musptr = (const unsigned char*)data;

            // haleyjd 04/04/10: scan forward for a MUS header. Evidently DMX was
            // capable of doing this, and would skip over any intervening data. That,
            // or DMX doesn't use the MUS header at all somehow.
            while (musptr < (const unsigned char*)data + len - sizeof(musheader)) {
                // if we found a likely header start, reset the mus pointer to that location,
                // otherwise just leave it alone and pray.
                if (!strncmp((const char*)musptr, "MUS\x1a", 4)) {
                    mem_fclose(instream);
                    instream = mem_fopen_read(musptr, muslen);
                    result = mus2mid(instream, outstream);
                    break;
                }

                musptr++;
                muslen--;
            }
        }
        if (result == 0) {
            mem_get_buf(outstream, &outbuf, &outbuf_len);

            // recopy so we can free the MEMFILE
            m_mus2midData = std::malloc(outbuf_len);
            if (m_mus2midData)
                memcpy(m_mus2midData, outbuf, outbuf_len);

            mem_fclose(instream);
            mem_fclose(outstream);

            if (m_mus2midData) {
                registerSongEx(m_mus2midData, outbuf_len, 0);
                return;
            }
        }
    }

    // lprintf(LO_ERROR, "RegisterSongEx: Failed\n");
}

void MusicManager::render(void* data, size_t len) {
    m_mutex.lock();

    m_currentPlayer->render(data, len);

    m_mutex.unlock();
}