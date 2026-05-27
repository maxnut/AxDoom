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

private:
    std::shared_ptr<doom::Mobj> m_mobj = nullptr;
    std::shared_ptr<Material> m_material = nullptr;
    GameObject* m_camera = nullptr;
    ParameterHandle m_textureParameter = nullptr;
    doom::Spritenum m_prevNum = doom::DOOM_NUMSPRITES;
    int m_prevFrame = -1;

    static std::shared_ptr<Texture> s_dummyTexture;
    static std::shared_ptr<Mesh> s_mesh;
    static std::shared_ptr<Shader> s_vs, s_ps;

COMPONENT_BASE(MobjComponent)
};