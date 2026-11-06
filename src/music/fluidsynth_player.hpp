#pragma once

#ifdef HAVE_FLUIDSYNTH

#include "midifile.h"
#include "music_player.hpp"
#include <fluidsynth.h>

class FluidSynthPlayer : public MusicPlayer {
public:
    ~FluidSynthPlayer() override { unregisterSong(); }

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
    void writeSamples(short* dest, int nsamp);

private:
    fluid_settings_t* m_settings = nullptr;
    fluid_synth_t* m_synth = nullptr;
    int m_font = 0;
    midi_event_t** m_events = nullptr;
    int m_eventpos = 0;
    midi_file_t* m_midifile = nullptr;

    bool m_playing = 0;
    bool m_paused = 0;
    bool m_looping = 0;
    double m_spmc = 0;
    double m_delta = 0;
    float m_volume = 0;
    int m_soundrate = 0;
};

#endif // HAVE_FLUIDSYNTH