#pragma once

#ifdef HAVE_MAD

#include "music/music_player.hpp"

extern "C" {
#include <synth.h>
#include <frame.h>
#include <stream.h>
}

class MadPlayer : public MusicPlayer {
public:
    ~MadPlayer() override { unregisterSong(); }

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
    short fixToShort(mad_fixed_t f);
    void renderEx(void* dest, unsigned numSamples);

private:
    mad_stream m_stream{};
    mad_frame m_frame{};
    mad_synth m_synth{};
    mad_header m_header{};

    int m_looping = 0;
    int m_volume = 0; // 0-15
    int m_samplerate_target = 0;
    int m_paused = 0;
    int m_playing = 0;

    const void* m_data = nullptr;
    int m_len = 0;

    int m_leftoversamps = 0; // number of extra samples
    // left over in mad decoder
    int m_leftoversamppos = 0;
};

#endif // HAVE_MAD