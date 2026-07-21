#undef PlaySound

#include "audio.hpp"
#include "raudio/raudio.h"

Audio::Audio() {
    InitAudioDevice();

    if (!IsAudioDeviceReady()) throw std::runtime_error("Failed to init audio device");
}

Audio::~Audio() {
    CloseAudioDevice();
}

void Audio::playSound(const Sound& sound, float volume, float pitch, float pan) {
    SetSoundVolume(sound, volume);
    SetSoundPitch(sound, pitch);
    SetSoundPan(sound, pan);
    PlaySound(sound);
}