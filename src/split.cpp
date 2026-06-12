#include "split.hpp"
#include "doom/map_types.hpp"

void Split::Entry::applyConstraint() {
    switch(m_type) {
        default: break;
        case LOWER: {
            if(m_vertex->m_position.y > m_constraint->floorheight) {
                m_vertex->m_position.y = m_constraint->floorheight;
            }
            break;
        }
    }
}