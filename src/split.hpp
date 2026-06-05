#pragma once

#include "doom/fixed.hpp"
#include "engine/render/mesh.hpp"
#include <memory>
#include <vector>

enum WallType { MIDDLE, UPPER, LOWER, MIDDLE_FLOATING };

struct Split {
    enum VertexMode {
        OnlyPosition,
        OnlyUV,
        Both
    };

    struct Entry {
        ::Vertex* m_vertex = nullptr;
        VertexMode m_mode = Both;
        uint8_t m_uvIdx = 0;
        WallType m_type;
        float m_texResY = 0;
        float m_texOffY = 0;
        const doom::Fixed* m_floorHeight = nullptr;
        const doom::Fixed* m_ceilingHeight = nullptr;
        bool m_unpegged = false;
    };
	std::vector<std::shared_ptr<Mesh>> m_affectedMeshes;
	std::vector<Entry> m_affectedVertices;
    std::vector<float> m_baseHeights;
    float m_baseHeight = 0;
    bool m_dirty = false;
};