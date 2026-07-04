#pragma once

#include "doom/fixed.hpp"
#include "doom_vertex.hpp"
#include <array>
#include <memory>
#include <vector>

namespace doom {
class Sector;
}

enum WallType { MIDDLE, UPPER, LOWER, MIDDLE_FLOATING };

struct Split {
    void recalculate();

    struct Entry {
        void recalculateVertices();

        std::array<DoomVertex*, 4> m_vertices;
        WallType m_type;
        float m_texResY = 0;
        float m_texOffY = 0;
        const doom::Fixed* m_floorHeight = nullptr;
        const doom::Fixed* m_ceilingHeight = nullptr;
        const doom::Sector* m_lowerUnpeggedSector = nullptr;
        bool m_unpegged = false;
    };
	std::vector<std::shared_ptr<DoomMesh>> m_affectedMeshes;
	std::vector<Entry> m_affectedLinedefs;
};