#pragma once

#include "doom/fixed.hpp"
#include "doom_vertex.hpp"
#include <memory>
#include <vector>

namespace doom {
class Sector;
}

enum WallType { MIDDLE, UPPER, LOWER, MIDDLE_FLOATING };

struct Split {
    enum VertexMode {
        OnlyPosition = 0,
        OnlyUV,
        Both
    };

    struct Entry {
        void applyConstraint();
        
        DoomVertex* m_vertex = nullptr;
        VertexMode m_mode = Both;
        uint8_t m_uvIdx = 0;
        WallType m_type;
        float m_texResY = 0;
        float m_texOffY = 0;
        const doom::Fixed* m_floorHeight = nullptr;
        const doom::Fixed* m_ceilingHeight = nullptr;
        bool m_unpegged = false;
        const doom::Sector* m_constraint = nullptr;
    };
	std::vector<std::shared_ptr<DoomMesh>> m_affectedMeshes;
	std::vector<Entry> m_affectedVertices;
    std::vector<float> m_baseHeights;
    float m_baseHeight = 0;
    bool m_dirty = false;
};