#include "split.hpp"
#include <algorithm>

void Split::recalculate() {
    for(auto& entry : m_affectedLinedefs) entry.recalculateVertices();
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

    if(height == 0) {
        ceilingHeight = floorHeight;
    }
    
    float v = height / m_texResY;
    float oy = m_texOffY / m_texResY;

    if (m_unpegged && m_type == WallType::LOWER) {
        float sheight = ceilingHeight - floorHeight;
        float sv = sheight / m_texResY;

        m_vertices[3]->m_texCoord.y = 1.f - sv + v;
        m_vertices[0]->m_texCoord.y = 1.f - sv;
        m_vertices[2]->m_texCoord.y = 1.f - sv + v;
        m_vertices[1]->m_texCoord.y = 1.f - sv;
    } else if ((!m_unpegged && m_type == WallType::UPPER) ||
               (m_unpegged && (m_type == WallType::MIDDLE || m_type == WallType::MIDDLE_FLOATING))) {
        m_vertices[3]->m_texCoord.y = v + oy;
        m_vertices[0]->m_texCoord.y = oy;
        m_vertices[2]->m_texCoord.y = v + oy;
        m_vertices[1]->m_texCoord.y = oy;
    } else if (m_type == WallType::MIDDLE_FLOATING) {
        // offset is applied on vertices. dont shift uvs
        m_vertices[3]->m_texCoord.y = 1.f;
        m_vertices[0]->m_texCoord.y = 1.f - v;
        m_vertices[2]->m_texCoord.y = 1.f;
        m_vertices[1]->m_texCoord.y = 1.f - v;
    } else {
        m_vertices[3]->m_texCoord.y = 1.f + oy;
        m_vertices[0]->m_texCoord.y = 1.f - v + oy;
        m_vertices[2]->m_texCoord.y = 1.f + oy;
        m_vertices[1]->m_texCoord.y = 1.f - v + oy;
    }

    m_vertices[0]->m_position.y = floorHeight;
    m_vertices[1]->m_position.y = floorHeight;
    m_vertices[2]->m_position.y = ceilingHeight;
    m_vertices[3]->m_position.y = ceilingHeight;
}