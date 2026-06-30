#pragma once

class MusicPlayer {
public:
    virtual ~MusicPlayer() = default;

    virtual const char* getName() = 0;
    virtual int init(int sampleRate) = 0;
    virtual void shutdown() = 0;
    virtual void setVolume(float volume) = 0;
    virtual void pause() = 0;
    virtual void resume() = 0;
    virtual bool registerSong(const void* data, unsigned length) = 0;
    virtual void unregisterSong() = 0;
    virtual void play(bool looping) = 0;
    virtual void stop() = 0;
    virtual void render(void* dest, unsigned numSamples) = 0;
};