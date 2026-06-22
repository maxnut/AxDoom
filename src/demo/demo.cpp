#include "demo.hpp"

Demo::Demo(const std::filesystem::path& path) {
    {
        std::ifstream t(path);
        std::stringstream buffer;
        buffer << t.rdbuf();
    }

    m_demoVersion = m_reader.readInt();
}