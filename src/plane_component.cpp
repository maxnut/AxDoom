#include "plane_component.hpp"
#include "engine/world/game_object.hpp"

void PlaneComponent::update() {
    return;
    if(m_previousHeight == *m_height) return;

    auto& tr = getGameObject()->getTransform();
    float offset = (m_height->toFloat() - m_baseHeight);
    tr.setPosition({tr.getPosition().x, offset, tr.getPosition().z});

    m_previousHeight = *m_height;
}

void PlaneComponent::setReferenceSector(const doom::Sector& sector, bool isCeiling) {
    if(isCeiling) {
        m_baseHeight = sector.ceilingheight.toFloat();
        m_previousHeight = sector.ceilingheight;
        m_height = &sector.ceilingheight;
        return;
    }

    m_baseHeight = sector.floorheight.toFloat();
    m_previousHeight = sector.floorheight;
    m_height = &sector.floorheight;
}