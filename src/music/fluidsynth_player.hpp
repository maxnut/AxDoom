#pragma once

#include "midifile.h"
#include "music_player.hpp"
#include <fluidsynth.h>

namespace doom {

class FluidSynthPlayer : public MusicPlayer {
public:
    const char* getName() override;
    int init(int sampleRate) override;
    void shutdown() override;
    void setVolume(int volume) override;
    void pause() override;
    void resume() override;
    bool registerSong(const void* data, unsigned length) override;
    void unregisterSong() override;
    void play(bool looping) override;
    void stop() override;
    void render(void* dest, unsigned numSamples) override;

private:
    void writeSamples(short* dest, int nsamp);

private:
    fluid_settings_t* f_set = nullptr;
    fluid_synth_t* f_syn = nullptr;
    int f_font;
    midi_event_t** events = nullptr;
    int eventpos;
    midi_file_t* midifile = nullptr;

    bool f_playing;
    bool f_paused;
    bool f_looping;
    double spmc;
    double f_delta;
    int f_volume;
    int f_soundrate;
};

}