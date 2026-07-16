#pragma once

#include <optional>
#include <string>
#include <vector>

struct Args {
    std::optional<std::string> iwad;
    std::vector<std::string> pwads;
    std::vector<std::string> demos;
    std::optional<std::string> demoRecord;

    std::optional<int> skill;
    std::optional<int> complevel;
    std::optional<int> warpMap;
    std::optional<int> warpEpisode;
};