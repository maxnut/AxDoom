#pragma once

#include "doom/info.hpp"
#include "doom/mobj.hpp"
#include "engine/render/material.hpp"
#include "engine/render/mesh.hpp"
#include "engine/render/shader.hpp"
#include "engine/world/component.hpp"

class MobjComponent : public Component {
public:
    void update() override;
    void onAdd() override;

    void updateTexture();

    void setMobj(std::shared_ptr<doom::Mobj> mobj) { m_mobj = mobj; }
    void setCamera(GameObject* camera) { m_camera = camera; }

    std::shared_ptr<doom::Mobj> getMobj() const { return m_mobj; }
    uint32_t getSpriteIdx() const { return m_spriteIdx; }

private:
    std::shared_ptr<doom::Mobj> m_mobj = nullptr;
    GameObject* m_camera = nullptr;
    doom::Spritenum m_prevNum = doom::DOOM_NUMSPRITES;
    int m_prevFrame = -1;
    uint32_t m_spriteIdx = 0;

COMPONENT_BASE(MobjComponent)
};