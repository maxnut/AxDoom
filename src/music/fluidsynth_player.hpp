#pragma once

#include "midifile.h"
#include "music_player.hpp"
#include <fluidsynth.h>

namespace doom {

class FluidSynthPlayer : public MusicPlayer {
public:
    ~FluidSynthPlayer();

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
    fluid_settings_t* f_set = nullptr;
    fluid_synth_t* f_syn = nullptr;
    int f_font = 0;
    midi_event_t** events = nullptr;
    int eventpos = 0;
    midi_file_t* midifile = nullptr;

    bool f_playing = 0;
    bool f_paused = 0;
    bool f_looping = 0;
    double spmc = 0;
    double f_delta = 0;
    float f_volume = 0;
    int f_soundrate = 0;
};

}