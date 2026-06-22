#pragma once

#include "wad/reader.hpp"

#include <filesystem>
#include <sstream>

class Demo {
public:
    Demo(const std::filesystem::path& file);

private:
    std::stringstream m_stream;
    wad::Reader m_reader{m_stream};
    int m_demoVersion = 0;
    int m_skill = 0;
    int m_episode = 0, m_map = 0;
};