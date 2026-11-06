#pragma once

#ifdef HAVE_VORBIS

#include "music/music_player.hpp"

#include <vorbis/vorbisfile.h>

struct VorbIO {
    const char* data = nullptr;
    size_t len = 0;
    size_t pos = 0;
};

class VorbisPlayer : public MusicPlayer {
public:
    ~VorbisPlayer() override { unregisterSong(); }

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
    void renderEx(void* dest, unsigned numSamples);

private:
// uncomment to allow (experiemntal) support for
// zdoom-style audio loops
#define ZDOOM_AUDIO_LOOP

    bool m_looping = false;
    bool m_paused = false;
    bool m_playing = false;
    int m_volume = 0; // 0-15
    int m_samplerate_target = 0;
    int m_samplerate_in = 0;

#ifdef ZDOOM_AUDIO_LOOP
    unsigned m_loop_from = 0;
    unsigned m_loop_to = 0;
    unsigned m_total_pos = 0;
#endif // ZDOOM_AUDIO_LOOP

    VorbIO m_io{};

    OggVorbis_File vf{};
};

#endif // HAVE_VORBIS