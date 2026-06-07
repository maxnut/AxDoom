#include "mobj_component.hpp"
#include "engine/core/app.hpp"
#include "engine/render/material.hpp"
#include "engine/world/components/mesh_renderer.hpp"
#include "engine/world/game_object.hpp"
#include "nvrhi/nvrhi.h"
#include "wad_manager.hpp"
#include "doom/game.hpp"
#include <memory>

void MobjComponent::update() {
    auto& tr = getGameObject()->getTransform();
    tr.setPosition({m_mobj->x.toFloat(), m_mobj->z.toFloat(), m_mobj->y.toFloat()});
    if(m_prevFrame != m_mobj->frame || m_prevNum != m_mobj->spritenum) {
        updateTexture();
    }
    m_prevNum = m_mobj->spritenum;
    m_prevFrame = m_mobj->frame;
    glm::vec3 objPos = tr.getGlobalPosition();
    glm::vec3 camPos = m_camera->getTransform().getGlobalPosition();
    glm::vec3 dir = camPos - objPos;
    dir.y = 0.0f;
    if (glm::length2(dir) < 0.0001f)
        return;

    dir = glm::normalize(dir);
    float angle = atan2(dir.x, dir.z);
    glm::quat rot = glm::angleAxis(angle, glm::vec3(0, 1, 0));
    tr.setRotation(rot);
}

void MobjComponent::updateTexture() {
    constexpr int FF_FRAMEMASK = 0x7fff;
    auto& sprites = WadManager::get()->getSprites();

    doom::SpriteDef& def = m_mobj->getGame()->m_spriteDefs[m_mobj->spritenum];
    doom::SpriteFrame& frame = def.m_spriteFrames[m_mobj->frame & FF_FRAMEMASK];

    uint32_t idx = 0;

    if(frame.m_rotate) {
        idx = frame.m_idx[0];
    }
    else {
        idx = frame.m_idx[0];
    }

    m_spriteIdx = idx;

    const SpriteEntry& entry = sprites[idx];
    getGameObject()->getTransform().setScale({entry.m_texture->getWidth() / 2, entry.m_texture->getHeight() / 2, 1});
}

void MobjComponent::onAdd() {
    auto& tr = getGameObject()->getTransform();
    tr.setScale({1, 1, 1});
}