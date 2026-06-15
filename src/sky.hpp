#pragma once

#include "engine/render/texture.hpp"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace sky {

enum CubeFace { POS_X, NEG_X, POS_Y, NEG_Y, POS_Z, NEG_Z };

struct SkyTexture {
    uint16_t sample(size_t x, size_t y) const;

    size_t m_width = 0;
    size_t m_height = 0;
    std::vector<uint16_t> m_indices;
};

std::shared_ptr<Texture> getSkyCubemap(std::vector<uint16_t> sky, size_t width, size_t height);

}