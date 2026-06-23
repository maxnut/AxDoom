#include "music_manager.hpp"
#include "fluidsynth_player.hpp"
#include "memio.h"
#include "mus2mid.h"
#include <array>
#include <cstring>
#include <memory>

namespace doom {

void MusicManager::dataCallback(ma_device* pDevice, void* pOutput, const void* pInput, ma_uint32 frameCount) {
    MusicManager* manager = (MusicManager*)pDevice->pUserData;
    manager->render(pOutput, frameCount);
}

MusicManager::MusicManager() {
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
}

MusicManager::~MusicManager() {
    ma_device_uninit(&m_maDevice);

    if(m_currentSong && m_currentPlayer) {
        m_currentPlayer->stop();
        m_currentPlayer->unregisterSong(m_currentSong);
    }
}

void MusicManager::playSong(int looping) {
    if (!m_currentSong)
        return;

    m_mutex.lock();
    m_currentPlayer->play(m_currentSong, looping);
    m_currentPlayer->setVolume(8);
    m_mutex.unlock();
}

void MusicManager::pauseSong() {
    if (!m_currentSong)
        return;
    m_mutex.lock();
    m_currentPlayer->pause();
    m_mutex.unlock();
}

void MusicManager::resumeSong() {
    if (!m_currentSong)
        return;
    m_mutex.lock();
    m_currentPlayer->resume();
    m_mutex.unlock();
}

void MusicManager::stopSong() {
    if (!m_currentSong)
        return;
    m_mutex.lock();
    m_currentPlayer->stop();
    m_mutex.unlock();
}

void MusicManager::unregisterSong() {
    if (!m_currentSong)
        return;
    m_mutex.lock();
    m_currentPlayer->unregisterSong(m_currentSong);
    m_currentSong = nullptr;
    if (m_mus2midData) {
        std::free(m_mus2midData);
        m_mus2midData = nullptr;
    }
    m_mutex.unlock();
}

bool MusicManager::registerSong(const void* data, size_t len) {
    return registerSongEx(data, len, true);
}

bool MusicManager::registerSongEx(const void* data, size_t len, bool trymus2mid) {
    int i, j;

    MEMFILE* instream;
    MEMFILE* outstream;
    void* outbuf;
    size_t outbuf_len;
    int result;

    if (m_currentSong)
        unregisterSong();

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
                    const void* temp_handle = m_musicPlayers[i]->registerSong(data, len);
                    if (temp_handle) {
                        m_mutex.lock();
                        m_currentPlayer = m_musicPlayers[i].get();
                        m_currentSong = (SongHandle)temp_handle;
                        m_mutex.unlock();
                        // lprintf(LO_DEBUG, "RegisterSongEx: Using player %s\n", music_players[i]->name());
                        return true;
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
                return registerSongEx(m_mus2midData, outbuf_len, 0);
            }
        }
    }

    // lprintf(LO_ERROR, "RegisterSongEx: Failed\n");
    return 0;
}

void MusicManager::render(void* data, size_t len) {
    m_mutex.lock();

    m_currentPlayer->render(data, len);

    m_mutex.unlock();
}

}