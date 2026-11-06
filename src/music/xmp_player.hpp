#pragma once

#ifdef HAVE_XMP

#include "music/music_player.hpp"

#include <xmp.h>

class XmpPlayer : public MusicPlayer {
public:
    ~XmpPlayer() override { unregisterSong(); }

    const char* getName() override;
    int init(int sampleRate) override;
    void shutdown() override;
    void setVolume(float volume) override;
    void pause() override;
    void resume() override;
    bool registerSong(std::span<char> data) override;
    void unregisterSong() override;
    void play(bool looping) override;
    void stop() override;
    void render(void* dest, unsigned numSamples) override;

private:
    xmp_context m_context = nullptr;
    int m_samplerate = 0;
    float m_volume = 0;
    bool m_looping = false;
    bool m_playing = false;
    bool m_paused = false;
};

#endif // HAVE_XMP