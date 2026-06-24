#pragma once

#include "doom/manager.hpp"
#include "doom/ticcmd.hpp"
#include "doom/type.hpp"
#include "wad/reader.hpp"
#include <filesystem>
#include <sstream>

namespace doom {

class DemoManager : public Manager {
public:
    DemoManager(Game* game) : Manager(game) {}

    void loadDemo(const std::filesystem::path& path);
    void tryPlaybackOneTick(TicCmd& cmd);
    void restartPlayback();

private:
    const uint8_t* loadDemoHeader(const uint8_t* demoP, unsigned int params);
    const uint8_t* readOptions(const uint8_t* demoP);
    const uint8_t* readOptions21(const uint8_t* demoP);
    CompLevel getOriginalDoomCompatLevel();
    void playbackOneTick(TicCmd& cmd, const uint8_t** dataP);
    void readExCmd(TicCmd& cmd, const uint8_t** dataP);

public:
    int m_skill, m_episode = 1, m_map = 0;
    int m_demoVersion;

private:
    std::vector<uint8_t> m_data;
    const uint8_t* m_beginPlaybackP = nullptr;
    const uint8_t* m_playbackP = nullptr;
};

}