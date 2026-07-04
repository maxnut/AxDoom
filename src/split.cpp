#include "split.hpp"
#include "doom/map_types.hpp"
#include <algorithm>

void Split::recalculate() {
    for (auto& entry : m_affectedLinedefs)
        entry.recalculateVertices();
}

void Split::Entry::recalculateVertices() {
    float floorHeight = m_floorHeight->toFloat();
    float ceilingHeight = m_ceilingHeight->toFloat();

    if (m_type == WallType::MIDDLE_FLOATING) {
        if (!m_unpegged)
            floorHeight = ceilingHeight - m_texResY;
        else
            ceilingHeight = floorHeight + m_texResY;

        floorHeight += m_texOffY;
        ceilingHeight += m_texOffY;
    }

    float height = std::max(ceilingHeight - floorHeight, 0.f);

    if (height == 0) {
        ceilingHeight = floorHeight;
    }

    float y1 = 0, y2 = 0;

    auto followFloor = [&]() {
        y1 = m_texResY;
        y2 = y1 - height;
    };
    auto followCeiling = [&]() {
        y1 = height;
        y2 = 0;
    };

    if (m_type == WallType::UPPER) {
        if (m_unpegged)
            followCeiling();
        else
            followFloor();
    } else if (m_type == WallType::LOWER) {
        if (m_unpegged) {
            float sectorHeight =
                m_lowerUnpeggedSector->ceilingheight.toFloat() - m_lowerUnpeggedSector->floorheight.toFloat();
            y1 = m_texResY + sectorHeight;
            y2 = m_texResY - height + sectorHeight;
        } else
            followCeiling();
    } else {
        if (m_unpegged)
            followFloor();
        else
            followCeiling();
    }

    m_vertices[0]->m_texCoord.y = y1;
    m_vertices[1]->m_texCoord.y = y1;
    m_vertices[2]->m_texCoord.y = y2;
    m_vertices[3]->m_texCoord.y = y2;
    m_vertices[0]->m_position.y = floorHeight;
    m_vertices[1]->m_position.y = floorHeight;
    m_vertices[2]->m_position.y = ceilingHeight;
    m_vertices[3]->m_position.y = ceilingHeight;
}