#pragma once

#include "doom/game.hpp"
#include "doom/info.hpp"
#include "engine/render/material.hpp"
#include "engine/render/mesh.hpp"
#include "engine/render/shader.hpp"
#include "engine/world/component.hpp"
#include "engine/world/components/mesh_renderer.hpp"

class PspriteComponent : public Component {
public:
    void update() override;
    void onAdd() override;

    void updateTexture();

    void setPsp(doom::PspDef* psp) { m_psp = psp; }
    void setGame(doom::Game* game) { m_game = game; }
    void saveBasePosition();

public:
    float m_pspriteScaleDiv = 400.f;

private:
    doom::PspDef* m_psp = nullptr;
    doom::Game* m_game = nullptr;
    std::shared_ptr<Material> m_material = nullptr;
    MeshRenderer* m_meshRenderer = nullptr;
    ParameterHandle m_textureParameter = nullptr;
    doom::Spritenum m_prevNum = doom::DOOM_NUMSPRITES;
    int m_prevFrame = -1;
    glm::vec3 m_basePos;

    static std::shared_ptr<Texture> s_dummyTexture;
    static std::shared_ptr<DoomMesh> s_mesh;
    static std::shared_ptr<Shader> s_vs, s_ps;

COMPONENT_BASE(PspriteComponent)
};