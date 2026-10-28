#include "music_manager.hpp"
#include "cast.hpp"
#include "events.hpp"
#include "settings.hpp"
#include "fluidsynth_player.hpp"
#include "memio.h"
#include "mus2mid.h"

#include <cstring>

using namespace doom;

void MusicManager::dataCallback(ma_device* pDevice, void* pOutput, const void* pInput, ma_uint32 frameCount) {
    MusicManager* manager = (MusicManager*)pDevice->pUserData;
    manager->render(pOutput, frameCount);
}

MusicManager::MusicManager() {
    m_musicPlayers.push_back(std::make_unique<FluidSynthPlayer>());
    for (auto& p : m_musicPlayers) p->init(44100);
    ma_device_config config = ma_device_config_init(ma_device_type_playback);

    config.playback.format = ma_format_s16;
    config.playback.channels = 2;
    config.sampleRate = 44100;
    config.dataCallback = &MusicManager::dataCallback;
    config.pUserData = this;

    if (ma_device_init(nullptr, &config, &m_maDevice) != MA_SUCCESS) return;

    ma_device_start(&m_maDevice);

    m_subscriptions.push_back(settings::addCallback("music.volume", [&]() {
        if (!m_currentPlayer) return;
        m_mutex.lock();
        m_currentPlayer->setVolume(settings::get<float>("music.volume", 8.f));
        m_mutex.unlock();
    }));

    m_subscriptions.push_back(events::playSong.subscribe([&](std::span<char> data, bool looping) {
        if (!registerSong(data)) return;
        playSong(looping);
    }));
    m_subscriptions.push_back(events::stopSong.subscribe([&]() { stopSong(); }));
    m_subscriptions.push_back(events::pauseSong.subscribe([&]() { pauseSong(); }));
    m_subscriptions.push_back(events::resumeSong.subscribe([&]() { resumeSong(); }));
}

MusicManager::~MusicManager() {
    if (m_currentPlayer) {
        m_currentPlayer->stop();
        m_currentPlayer->unregisterSong();
    }

    ma_device_uninit(&m_maDevice);
}

void MusicManager::playSong(bool looping) {
    if (!m_currentPlayer) return;

    m_mutex.lock();
    m_currentPlayer->setVolume(settings::get<float>("music.volume", 8.f));
    m_currentPlayer->play(looping);
    m_mutex.unlock();
}

void MusicManager::pauseSong() {
    if (!m_currentPlayer) return;

    m_mutex.lock();
    m_currentPlayer->pause();
    m_mutex.unlock();
}

void MusicManager::resumeSong() {
    if (!m_currentPlayer) return;

    m_mutex.lock();
    m_currentPlayer->resume();
    m_mutex.unlock();
}

void MusicManager::stopSong() {
    if (!m_currentPlayer) return;

    m_mutex.lock();
    m_currentPlayer->stop();
    m_mutex.unlock();
}

void MusicManager::unregisterSong() {
    m_mutex.lock();
    if (m_currentPlayer) m_currentPlayer->unregisterSong();
    if (m_mus2midData) {
        std::free(m_mus2midData);
        m_mus2midData = nullptr;
    }
    m_mutex.unlock();
}

bool MusicManager::registerSong(std::span<char> data) {
    return registerSongEx(data, true);
}

bool MusicManager::registerSongEx(std::span<char> data, bool trymus2mid) {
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

    if (data.size() > 4 && std::memcmp(data.data(), "MUS", 3) != 0) {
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
                    if (m_musicPlayers[i]->registerSong(data)) {
                        m_mutex.lock();
                        m_currentPlayer = m_musicPlayers[i].get();
                        m_currentPlayer->setVolume(settings::get<float>("music.volume", 8.f));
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
    if (data.size() > 4 && trymus2mid) {
        instream = mem_fopen_read(data.data(), data.size());
        outstream = mem_fopen_write();

        // e6y: from chocolate-doom
        // New mus -> mid conversion code thanks to Ben Ryves <benryves@benryves.com>
        // This plays back a lot of music closer to Vanilla Doom - eg. tnt.wad map02
        result = mus2mid(instream, outstream);
        if (result != 0) {
            size_t muslen = data.size();
            const unsigned char* musptr = (const unsigned char*)data.data();

            // haleyjd 04/04/10: scan forward for a MUS header. Evidently DMX was
            // capable of doing this, and would skip over any intervening data. That,
            // or DMX doesn't use the MUS header at all somehow.
            while (musptr < (const unsigned char*)data.data() + data.size() - sizeof(musheader)) {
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
            if (m_mus2midData) memcpy(m_mus2midData, outbuf, outbuf_len);

            mem_fclose(instream);
            mem_fclose(outstream);

            if (m_mus2midData) {
                registerSongEx({cast<char>(m_mus2midData), outbuf_len}, 0);
                return true;
            }
        }
    }

    // lprintf(LO_ERROR, "RegisterSongEx: Failed\n");
    return false;
}

void MusicManager::render(void* data, size_t len) {
    if (!m_currentPlayer) {
        std::memset(data, 0, len * 4);
        return;
    }

    m_mutex.lock();
    m_currentPlayer->render(data, len);
    m_mutex.unlock();
}