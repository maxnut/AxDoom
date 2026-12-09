#include "split.hpp"
#include "doom/map_types.hpp"

std::pair<float, float> SkyWallParams::bounds() const {
    constexpr float SKY_WALL_EXTENT = 100000.f;

    float selfCeiling = m_self->ceilingheight.toFloat();
    float selfFloor = m_self->floorheight.toFloat();

    if (m_ceiling) {
        if (!m_other) return {selfCeiling, SKY_WALL_EXTENT};

        float otherCeiling = m_other->ceilingheight.toFloat();
        float otherFloor = m_other->floorheight.toFloat();

        if (m_otherSky && otherCeiling <= otherFloor) return {otherFloor + m_bias, SKY_WALL_EXTENT};
        if (m_otherSky && otherCeiling > selfFloor) return {selfCeiling, selfCeiling};

        float base =
            selfCeiling < otherFloor ? std::min(selfCeiling, otherCeiling) : std::max(selfCeiling, otherCeiling);
        return {base, SKY_WALL_EXTENT};
    }

    if (!m_other) return {-SKY_WALL_EXTENT, selfFloor};

    float otherCeiling = m_other->ceilingheight.toFloat();
    float otherFloor = m_other->floorheight.toFloat();

    if (m_otherSky && otherCeiling <= otherFloor) return {-SKY_WALL_EXTENT, otherFloor};
    if (m_otherSky && otherFloor < selfCeiling) return {selfFloor, selfFloor};

    float top = selfFloor > otherCeiling ? std::max(selfFloor, otherFloor) : std::min(selfFloor, otherFloor);
    return {-SKY_WALL_EXTENT, top};
}

void Split::recalculate() {
    for (auto& entry : m_affectedLinedefs) entry.recalculateVertices();
}

void Split::Entry::recalculateVertices() {
    if (m_type == WallType::SKY_CEILING || m_type == WallType::SKY_FLOOR) {
        auto pair = m_sky.bounds();
        m_vertices[0]->m_position.y = pair.first;
        m_vertices[1]->m_position.y = pair.first;
        m_vertices[2]->m_position.y = pair.second;
        m_vertices[3]->m_position.y = pair.second;
        return;
    }

    float floorHeight = m_floorHeight->toFloat();
    float ceilingHeight = m_ceilingHeight->toFloat();

    float ogf = floorHeight, ogc = ceilingHeight;
    float remf = 0, remc = 0;

    if (m_type == WallType::MIDDLE_FLOATING) {
        if (!m_unpegged)
            floorHeight = ceilingHeight - m_texResY;
        else
            ceilingHeight = floorHeight + m_texResY;

        floorHeight += m_texOffY;
        ceilingHeight += m_texOffY;

        if (floorHeight < ogf) {
            remf = ogf - floorHeight;
            floorHeight = ogf;
        }

        if (ceilingHeight > ogc) {
            remc = ceilingHeight - ogc;
            ceilingHeight = ogc;
        }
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
    } else if (m_type == WallType::MIDDLE_FLOATING) {
        y1 = m_texResY - remf;
        y2 = remc;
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