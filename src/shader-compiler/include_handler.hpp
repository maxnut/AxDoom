#pragma once

#include <optional>
#include <string>

class IIncludeHandler {
public:
    virtual ~IIncludeHandler() = default;

    virtual std::optional<std::string> load(
        const std::string& requested,
        const std::string& from
    ) = 0;
};