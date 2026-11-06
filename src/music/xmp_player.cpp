#include "xmp_player.hpp"

#ifdef HAVE_XMP

const char* XmpPlayer::getName() {
    return "libxmp tracker player";
}

int XmpPlayer::init(int samplerate) {
    m_samplerate = samplerate;
    m_context = xmp_create_context();

    if (!m_context) {
        spdlog::warn("XmpPlayer::init: failed to create context.");
        return 0;
    }

    return 1;
}

void XmpPlayer::shutdown() {
    xmp_free_context(m_context);
    m_context = nullptr;
}

void XmpPlayer::setVolume(float v) {
    m_volume = v / 15.0f;
}

bool XmpPlayer::registerSong(std::span<char> data) {
    if (xmp_load_module_from_memory(m_context, data.data(), data.size()) < 0) {
        return false;
    }

    return true;
}

void XmpPlayer::unregisterSong() {
    xmp_stop_module(m_context);
    xmp_end_player(m_context);
    xmp_release_module(m_context);
}

void XmpPlayer::play(bool looping) {
    if (xmp_start_player(m_context, m_samplerate, 0) < 0) {
        spdlog::warn("XmpPlayer::play: failed to start player.");
        m_playing = false;
        return;
    }

    xmp_set_player(m_context, XMP_PLAYER_VOLUME, 100);
    m_looping = looping;
    m_playing = true;
}

void XmpPlayer::stop() {
    m_playing = false;
}

void XmpPlayer::pause() {
    m_paused = true;
}

void XmpPlayer::resume() {
    m_paused = false;
}

void XmpPlayer::render(void* dest, unsigned nsamp) {
    if (m_playing && !m_paused) {
        if (xmp_play_buffer(m_context, dest, nsamp * 4, m_looping ? 0 : 1) == 0) {
            short* sdest = (short*)dest;

            for (int i = 0; i < nsamp * 2; i++) {
                sdest[i] = (short)(sdest[i] * m_volume);
            }
        } else {
            if (m_looping) {
                xmp_restart_module(m_context);
                xmp_set_position(m_context, 0);
            } else {
                stop();
            }

            memset(dest, 0, nsamp * 4);
        }
    } else {
        memset(dest, 0, nsamp * 4);
    }
}

#endif // HAVE_XMP