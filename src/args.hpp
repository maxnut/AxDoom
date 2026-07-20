#pragma once

struct Args {
    std::optional<std::string> iwad;
    std::vector<std::string> pwads;
    std::optional<std::string> demo;
    std::optional<std::string> demoRecord;

    std::optional<int> skill;
    std::optional<int> complevel;
    std::optional<int> warpMap;
    std::optional<int> warpEpisode;
    bool fastMonsters = false, monstersRespawn = false, noMonsters = false;
};