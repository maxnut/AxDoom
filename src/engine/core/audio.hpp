#pragma once

class Sound;

class Audio {
public:
    Audio();
    ~Audio();

    void playSound(const Sound& sound, float volume, float pitch, float pan, bool loop);
};