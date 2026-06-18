#include "shader-compiler/file_include_handler.hpp"

#include <fstream>

std::optional<std::string> FileIncludeHandler::load(const std::string& requested, const std::string& from) {
    for (const auto& base : m_paths) {
        auto full = base / requested;
        if (std::filesystem::exists(full)) {
            std::ifstream file(full);
            return std::string(
                (std::istreambuf_iterator<char>(file)),
                std::istreambuf_iterator<char>()
            );
        }
    }
    return std::nullopt;
}