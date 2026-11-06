#pragma once

#include "doom/ticcmd.hpp"
#include "doom/type.hpp"

namespace doom {

struct FileLump {
    int filepos;
    int size;
    char name[8];
};

struct WadInfo {
    const FileLump* lumpForName(const char* name);

    char identification[4]; // Should be "IWAD" or "PWAD".
    int numlumps;
    int infotableofs;
};

class DemoManager {
public:
    DemoManager(Game* game)
        : m_game(game) {}

    void loadDemo(const std::filesystem::path& path);
    void tryPlaybackOneTick(TicCmd& cmd);
    void restartPlayback();
    void resetRecording(size_t upTo) { m_recordData.resize(upTo); }

    void beginRecording();
    void writeTicCmd(TicCmd& cmd);
    int endRecording(const std::filesystem::path& path);
    
    size_t recordedSoFar() const { return m_recordData.size(); }

    static std::vector<uint8_t> getExDemoFooter(const std::filesystem::path& path, GameType type);
    static WadInfo* readPWADTable(std::span<uint8_t> data);

private:
    const uint8_t* loadDemoHeader(const uint8_t* demoP, unsigned int params);
    const uint8_t* readOptions(const uint8_t* demoP);
    const uint8_t* readOptions21(const uint8_t* demoP);
    CompLevel getOriginalDoomCompatLevel();
    void playbackOneTick(TicCmd& cmd, const uint8_t** dataP);
    void readExCmd(TicCmd& cmd, const uint8_t** dataP);

    void writeToDemo(std::span<uint8_t> data);
    void writeExCmd(uint8_t** demoP, TicCmd& cmd);
    void writeFooter();
    uint8_t* writeOptions21(uint8_t* demoP);
    uint8_t* writeOptions(uint8_t* demoP);

    size_t optionsSize();

    static const uint8_t* skipDemoHeader(const uint8_t* demoP, int& bytesPerTic, GameType type);
    static const uint8_t* demoMarkerPosition(std::span<uint8_t> data, GameType type);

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