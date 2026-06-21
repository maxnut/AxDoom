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
    const SongHandle registerSong(const void* data, unsigned length) override;
    void unregisterSong(SongHandle handle) override;
    void play(SongHandle handle, int looping) override;
    void stop() override;
    void render(void* dest, unsigned numSamples) override;

private:
    void writeSamples(short* dest, int nsamp);

private:
    fluid_settings_t* f_set;
    fluid_synth_t* f_syn;
    int f_font;
    midi_event_t** events;
    int eventpos;
    midi_file_t* midifile;

    int f_playing;
    int f_paused;
    int f_looping;
    int f_volume;
    double spmc;
    double f_delta;
    int f_soundrate;
};

}