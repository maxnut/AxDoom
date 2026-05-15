#include "mobj_component.hpp"
#include "engine/core/app.hpp"
#include "engine/render/material.hpp"
#include "engine/world/components/mesh_renderer.hpp"
#include "engine/world/game_object.hpp"
#include "nvrhi/nvrhi.h"
#include "wad_manager.hpp"
#include "doom/game.hpp"
#include <memory>

std::shared_ptr<Mesh> MobjComponent::s_mesh = nullptr;
std::shared_ptr<Texture> MobjComponent::s_dummyTexture = nullptr;
std::shared_ptr<Material> MobjComponent::s_material = nullptr;
uint32_t MobjComponent::s_texSlot = 0;
uint32_t MobjComponent::s_samplerSlot = 0;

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

    size_t idx = 0;

    if(frame.m_rotate) {
        idx = frame.m_idx[0];
    }
    else {
        idx = frame.m_idx[0];
    }

    const SpriteEntry& entry = sprites[idx];
    m_material->setTexture(s_texSlot, entry.m_texture->getHandle());
    getGameObject()->getTransform().setScale({entry.m_texture->getWidth() / 2, entry.m_texture->getHeight() / 2, 1});
}

void MobjComponent::onAdd() {
    if(!s_dummyTexture) {
        std::array<unsigned char, 16> pixels {0, 0, 0, 255, 255, 0, 255, 255, 255, 0, 255, 255, 0, 0, 0, 255};
        s_dummyTexture = App::get()->getAssetManager()->getTexture(pixels, 2, 2);
    }
    if(!s_mesh) {
        s_mesh = std::make_shared<Mesh>();
        s_mesh->addVertex({ { -1.0f,  0.0f, 0.0f }, { 0.0f, 1.0f } });
        s_mesh->addVertex({ {  1.0f,  0.0f, 0.0f }, { 1.0f, 1.0f } });
        s_mesh->addVertex({ {  1.0f,  2.0f, 0.0f }, { 1.0f, 0.0f } });
        s_mesh->addVertex({ { -1.0f,  2.0f, 0.0f }, { 0.0f, 0.0f } });
        s_mesh->addIndex(0); s_mesh->addIndex(1); s_mesh->addIndex(2);
        s_mesh->addIndex(0); s_mesh->addIndex(2); s_mesh->addIndex(3);
        s_mesh->build(App::get()->getDeviceManager(), true);
    }

    if(!s_material) {
        auto vs = App::get()->getAssetManager()->getShader("shader.hlsl", "VSMain", ShaderType::Vertex, ShaderLanguage::HLSL);
        auto ps = App::get()->getAssetManager()->getShader("shader.hlsl", "PSMain", ShaderType::Pixel, ShaderLanguage::HLSL);
        s_material = std::make_shared<Material>(vs, ps);
        s_texSlot = s_material->addTexture("t0");
        s_samplerSlot = s_material->addSampler("s0");
    }

    m_material = std::make_shared<MaterialInstance>(s_material);
    m_material->setTexture(s_texSlot, s_dummyTexture);
    m_material->setSampler(s_samplerSlot, nvrhi::SamplerDesc().setAllFilters(false).setAllAddressModes(nvrhi::SamplerAddressMode::Wrap));
    auto meshRenderer = getGameObject()->getComponent<MeshRenderer>();
    meshRenderer->setMaterial(m_material);
    meshRenderer->setMesh(s_mesh);

    auto& tr = getGameObject()->getTransform();
    tr.setScale({1, 1, 1});
}