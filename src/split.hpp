#pragma once

#include "doom/fixed.hpp"
#include "doom_vertex.hpp"

namespace doom {
class Sector;
}

enum WallType { MIDDLE, UPPER, LOWER, MIDDLE_FLOATING, SKY_CEILING, SKY_FLOOR, FLOOD_LOWER, FLOOD_UPPER };

struct SkyWallParams {
    std::pair<float, float> bounds() const;

    const doom::Sector* m_self = nullptr;
    const doom::Sector* m_other = nullptr;
    float m_bias = 0;
    bool m_ceiling = true;
    bool m_otherSky = false;
};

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
        SkyWallParams m_sky;
    };
	std::vector<std::shared_ptr<DoomMesh>> m_affectedMeshes;
	std::vector<Entry> m_affectedLinedefs;
};