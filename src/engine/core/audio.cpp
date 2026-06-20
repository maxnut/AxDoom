#undef PlaySound

#include "audio.hpp"
#include "raudio/raudio.h"
#include <stdexcept>

Audio::Audio() {
    InitAudioDevice();

    if (!IsAudioDeviceReady())
        throw std::runtime_error("Failed to init audio device");
}

Audio::~Audio() {
    CloseAudioDevice();
}

void Audio::playSound(const Sound& sound) {
    PlaySound(sound);
}