#pragma once

#include <array>
#include <string>

namespace wad {

    template<std::size_t N>
    std::string arrayToString(const std::array<char, N>& arr) {
        std::string filteredArrayStr;
        for (char c : arr) {
            if (c != '\0' && c != ' ') {
                filteredArrayStr += c;
            }
        }

        return filteredArrayStr;
    }

}