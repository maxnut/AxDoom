#pragma once

#include "doom/map_types.hpp"
#include "engine/world/component.hpp"

class PlaneComponent : public Component {
public:
    void update() override;

    void setReferenceSector(const doom::Sector& sector, bool isCeiling);

private:
    const doom::Fixed* m_height = nullptr;
    doom::Fixed m_previousHeight = 0;
    float m_baseHeight = 0;

COMPONENT_BASE(PlaneComponent)
};