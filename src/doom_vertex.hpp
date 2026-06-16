#pragma once

#include "engine/render/mesh.hpp"
#include "glm/vec2.hpp"
#include "glm/vec3.hpp"
#include "nvrhi/nvrhi.h"

class DoomVertex {
public:
    glm::vec3 m_position;
    glm::vec2 m_texCoord;
    uint32_t m_sectorIndex = 0;
    glm::ivec2 m_sideAndTexIndex = {0,0}; // only useful if mesh is wall, obviously

    static std::array<nvrhi::VertexAttributeDesc, 4> attributes;

    bool operator==(const DoomVertex& other) const {
        return m_position == other.m_position && m_texCoord == other.m_texCoord && m_sectorIndex == other.m_sectorIndex && m_sideAndTexIndex == other.m_sideAndTexIndex;
    }
};

namespace std {
template <> struct hash<DoomVertex> {
    std::size_t operator()(const DoomVertex& v) const {
        std::size_t seed = 0;
        nvrhi::hash_combine(seed, v.m_position.x);
        nvrhi::hash_combine(seed, v.m_position.y);
        nvrhi::hash_combine(seed, v.m_position.z);
        nvrhi::hash_combine(seed, v.m_texCoord.x);
        nvrhi::hash_combine(seed, v.m_texCoord.y);
        nvrhi::hash_combine(seed, v.m_sectorIndex);
        nvrhi::hash_combine(seed, v.m_sideAndTexIndex.x);
        nvrhi::hash_combine(seed, v.m_sideAndTexIndex.y);
        return seed;
    }
};
}

class DoomMesh : public MeshTemplate<DoomVertex> {
public:
    enum class Kind : uint32_t { Wall = 0, Psprite, Floor, Ceiling, SkyWall, SkyFloor, SkyCeiling };

    DoomMesh(Kind kind) : m_kind(kind) {}

    Kind getKind() const { return m_kind; }
    const std::vector<uint32_t>& getSectors() { return m_sectors; }

private:
    Kind m_kind = Kind::Wall;
    std::vector<uint32_t> m_sectors;

friend class Mesher;
};