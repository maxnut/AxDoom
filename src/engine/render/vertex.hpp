#pragma once

#include "glm/vec2.hpp"
#include "glm/vec3.hpp"
#include "nvrhi/nvrhi.h"

class Vertex {
public:
    glm::vec3 m_position;
    glm::vec2 m_texCoord;

    static std::array<nvrhi::VertexAttributeDesc, 2> attributes;

    bool operator==(const Vertex& other) const {
        return m_position == other.m_position && m_texCoord == other.m_texCoord;
    }
};

namespace std {
    template<>
    struct hash<Vertex>
    {
        std::size_t operator()(const Vertex &v) const
        {
            std::size_t seed = 0;
            hash<float> hasher;
            seed ^= hasher(v.m_position.x) + 0x9e3779b9 + (seed << 6) + (seed >> 2);
            seed ^= hasher(v.m_position.y) + 0x9e3779b9 + (seed << 6) + (seed >> 2);
            seed ^= hasher(v.m_position.z) + 0x9e3779b9 + (seed << 6) + (seed >> 2);
            seed ^= hasher(v.m_texCoord.x) + 0x9e3779b9 + (seed << 6) + (seed >> 2);
            seed ^= hasher(v.m_texCoord.y) + 0x9e3779b9 + (seed << 6) + (seed >> 2);
            return seed;
        }
    };
}