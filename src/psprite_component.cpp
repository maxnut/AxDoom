#include "psprite_component.hpp"
#include "doom/player.hpp"
#include "engine/core/app.hpp"
#include "engine/render/material.hpp"
#include "engine/world/components/mesh_renderer.hpp"
#include "engine/world/game_object.hpp"
#include "nvrhi/nvrhi.h"
#include "shaders.hpp"
#include "wad_manager.hpp"
#include "doom/game.hpp"
#include <memory>

std::shared_ptr<Texture> PspriteComponent::s_dummyTexture = nullptr;
std::shared_ptr<Shader> PspriteComponent::s_vs = nullptr;
std::shared_ptr<Shader> PspriteComponent::s_ps = nullptr;

void PspriteComponent::update() {
    auto& tr = getGameObject()->getTransform();
    glm::vec3 off = glm::vec3(m_psp->sx.toFloat(), -m_psp->sy.toFloat(), 0) / m_pspriteScaleDiv;
    tr.setPosition(m_basePos + off);

    if(!m_psp->state) {
        m_meshRenderer->setVisible(false);
        return;
    }
    m_meshRenderer->setVisible(true);
    
    int frame = m_psp->state->m_frame;
    doom::Spritenum num = (doom::Spritenum)m_psp->state->m_sprite;
    if(m_prevFrame != frame || m_prevNum != num) {
        updateTexture();
    }
    if(m_player->subsector && m_prevSector != m_player->subsector->sector->m_sectorIndex) {
        updateSector();
    }
    m_prevNum = num;
    m_prevFrame = frame;
}

void PspriteComponent::updateTexture() {

    constexpr int FF_FRAMEMASK = 0x7fff;
    auto& sprites = WadManager::get()->getSprites();

    int framenum = m_psp->state->m_frame;
    doom::Spritenum num = (doom::Spritenum)m_psp->state->m_sprite;

    doom::SpriteDef& def = m_player->getGame()->m_spriteDefs[num];
    doom::SpriteFrame& frame = def.m_spriteFrames[framenum & FF_FRAMEMASK];

    size_t idx = 0;

    if(frame.m_rotate) {
        idx = frame.m_idx[0];
    }
    else {
        idx = frame.m_idx[0];
    }

    const SpriteEntry& entry = sprites[idx];
    m_material->setTexture(m_textureParameter, entry.m_texture);
    getGameObject()->getTransform().setScale({entry.m_texture->getWidth() / m_pspriteScaleDiv, entry.m_texture->getHeight() / m_pspriteScaleDiv, 1});
}

void PspriteComponent::onAdd() {
    if(!s_dummyTexture) {
        std::array<uint16_t, 4> pixels {0x102, 0x102, 0x102, 0x102};
        s_dummyTexture = App::get()->getAssetManager()->getTexture((uint8_t*)pixels.data(), 2, 2, nvrhi::Format::R16_UINT, 2);
    }
    m_mesh = std::make_shared<DoomMesh>(DoomMesh::Kind::Psprite);
    m_mesh->addVertex({ { -1.0f,  -1.0f, 0.0f }, { 1.0f, 1.0f } });
    m_mesh->addVertex({ {  1.0f,  -1.0f, 0.0f }, { 0.0f, 1.0f } });
    m_mesh->addVertex({ {  1.0f,  1.0f, 0.0f }, { 0.0f, 0.0f } });
    m_mesh->addVertex({ { -1.0f,  1.0f, 0.0f }, { 1.0f, 0.0f } });
    m_mesh->addIndex(0); m_mesh->addIndex(1); m_mesh->addIndex(2);
    m_mesh->addIndex(0); m_mesh->addIndex(2); m_mesh->addIndex(3);
    m_mesh->build(true);

    m_material = std::make_shared<Material>(Shaders::getBaseVertexShader(), Shaders::getBasePixelShader());
    m_textureParameter = m_material->getParameter("g_texture");
    m_material->setTexture(m_textureParameter, s_dummyTexture);
    m_material->setTexture("g_palettes", WadManager::get()->getPalettesTexture());
    m_material->setTexture("g_colormaps", WadManager::get()->getColormapTexture());
    m_meshRenderer = getGameObject()->getComponent<MeshRenderer>();
    m_meshRenderer->setMaterial(m_material);
    m_meshRenderer->setMesh(m_mesh);

    auto& tr = getGameObject()->getTransform();
    tr.setScale({1, 1, 1});
}

void PspriteComponent::saveBasePosition() {
    m_basePos = getGameObject()->getTransform().getPosition();
}

void PspriteComponent::updateSector() {
    for(auto& vertex : m_mesh->getVertices()) {
        vertex.m_sectorIndex = m_player->subsector->sector->m_sectorIndex;
    }
    m_mesh->updateVertices();
}

void PspriteComponent::setup(doom::Player* player, doom::PsprNum psp, Buffer sectorBuffer) {
    m_player = player;
    m_psp = &player->psprites[psp];
    m_material->replaceStructuredBuffer("g_sectorBuf", sectorBuffer, player->getGame()->m_map.m_sectors.size());
}