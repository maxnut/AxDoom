#pragma once

#include "doom/ticcmd.hpp"
#include "doom/type.hpp"
#include "wad/reader.hpp"
#include <filesystem>
#include <span>
#include <sstream>

namespace doom {

class DemoManager {
public:
    DemoManager(Game* game) : m_game(game) {}

    void loadDemo(const std::filesystem::path& path);
    void tryPlaybackOneTick(TicCmd& cmd);
    void restartPlayback();

    void beginRecording();
    void writeTicCmd(TicCmd& cmd);
    int endRecording(const std::filesystem::path& path);

private:
    const uint8_t* loadDemoHeader(const uint8_t* demoP, unsigned int params);
    const uint8_t* readOptions(const uint8_t* demoP);
    const uint8_t* readOptions21(const uint8_t* demoP);
    CompLevel getOriginalDoomCompatLevel();
    void playbackOneTick(TicCmd& cmd, const uint8_t** dataP);
    void readExCmd(TicCmd& cmd, const uint8_t** dataP);

    void writeToDemo(std::span<uint8_t> data);
    void writeExCmd(uint8_t** demoP, TicCmd& cmd);
    uint8_t* writeOptions21(uint8_t* demoP);
    uint8_t* writeOptions(uint8_t* demoP);

    size_t optionsSize();

public:
    int m_skill, m_episode = 1, m_map = 0;
    int m_demoVersion;

private:
    std::vector<uint8_t> m_playbackData;
    const uint8_t* m_beginPlaybackP = nullptr;
    const uint8_t* m_playbackP = nullptr;
    std::vector<uint8_t> m_recordData;
    uint8_t m_bytesPerTic = 0;
    bool m_exCmdEnabled = false;
    size_t m_demoTics = 0;

    Game* m_game = nullptr;
};

}