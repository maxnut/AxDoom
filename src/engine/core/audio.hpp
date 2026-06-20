#pragma once

class Sound;

class Audio {
public:
    Audio();
    ~Audio();

    void playSound(const Sound& sound);
};