#pragma once

#include <optional>
#include <string>
#include <vector>

struct Args {
    std::optional<std::string> iwad;
    std::vector<std::string> pwads;
    std::vector<std::string> demos;

    int skill = 3;
    int complevel = 9;
    std::optional<int> warpMap;
    std::optional<int> warpEpisode;
};