#pragma once

#include "include_handler.hpp"

#include <filesystem>
#include <vector>

class FileIncludeHandler : public IIncludeHandler {
public:
    FileIncludeHandler(const std::vector<std::filesystem::path>& paths) : m_paths(paths) {}

    std::optional<std::string> load(const std::string& requested, const std::string& from) override;

private:
    std::vector<std::filesystem::path> m_paths;
};