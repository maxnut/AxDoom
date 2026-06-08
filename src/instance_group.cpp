#include "instance_group.hpp"
#include "engine/core/app.hpp"
#include "engine/render/buffer.hpp"
#include "engine/world/game_object.hpp"
#include "nvrhi/nvrhi.h"
#include "shader-compiler/types.hpp"
#include "wad_manager.hpp"

static std::string code = R"(
#pragma pack_matrix(column_major)

cbuffer SceneConstants : register(b0) {
    float4x4 view;
    float4x4 proj;
};

struct SData {
    float4x4 model;
    uint index;
};
StructuredBuffer<SData> g_buf : register(t1, space1);

void VSMain(
	float3 i_pos : POSITION,
    float2 i_uv : TEXCOORD0,
    uint instanceID : SV_InstanceID,
	out float4 o_pos : SV_Position,
	out float2 o_uv : TEXCOORD0,
    nointerpolation out uint o_index : TEXCOORD1
) {
    SData data = g_buf[instanceID];
    o_pos = mul(proj, mul(view, mul(data.model, float4(i_pos, 1))));
    o_uv = i_uv;
    o_index = data.index;
}

SamplerState g_sampler : register(s0);
Texture2D g_textures[] : register(t0, space2);


void PSMain(
	in float4 i_pos : SV_Position,
	in float2 i_uv : TEXCOORD0,
    nointerpolation in uint i_index : TEXCOORD1,
	out float4 o_col : SV_Target0
) {
    float4 col = g_textures[NonUniformResourceIndex(i_index)].Sample(g_sampler, i_uv);
    if(col.a == 0) discard;
    o_col = col;
}
)";

std::shared_ptr<Mesh> InstanceGroup::s_mesh = nullptr;
std::shared_ptr<Shader> InstanceGroup::s_vs = nullptr;
std::shared_ptr<Shader> InstanceGroup::s_ps = nullptr;
nvrhi::DescriptorTableHandle InstanceGroup::s_textureTable = nullptr;
uint64_t InstanceGroup::s_textureTableHash = 0;
nvrhi::BindingLayoutHandle InstanceGroup::s_bindingLayout = nullptr;

InstanceGroup::InstanceGroup(Buffer sceneConstants, doom::Game* game, nvrhi::BindingSetHandle sceneSet) : m_sceneBindingSet(sceneSet) {
    if (!s_vs) {
        s_vs =
            App::get()->getAssetManager()->getShaderFromCode(code, "VSMain", ShaderType::Vertex, ShaderLanguage::HLSL);
    }
    if (!s_ps) {
        s_ps =
            App::get()->getAssetManager()->getShaderFromCode(code, "PSMain", ShaderType::Pixel, ShaderLanguage::HLSL);
    }

    auto device = App::get()->getDeviceManager()->getDevice();

    if (!s_textureTable || s_textureTableHash != WadManager::get()->getWadHash()) {
        s_textureTableHash = WadManager::get()->getWadHash();
        auto& sprites = WadManager::get()->getSprites();

        nvrhi::BindlessLayoutDesc bindlessDesc;
        bindlessDesc.setVisibility(nvrhi::ShaderType::All);
        bindlessDesc.setMaxCapacity(sprites.size());
        bindlessDesc.addRegisterSpace(nvrhi::BindingLayoutItem::Texture_SRV(0));
        auto bindlessLayout = device->createBindlessLayout(bindlessDesc);
        s_textureTable = device->createDescriptorTable(bindlessLayout);

        for (size_t i = 0; i < sprites.size(); i++) {
            nvrhi::BindingSetItem item = nvrhi::BindingSetItem::Texture_SRV(i, sprites[i].m_texture->getHandle());
            device->writeDescriptorTable(s_textureTable, item);
        }
    }

    if (!s_mesh) {
        s_mesh = std::make_shared<Mesh>();
        s_mesh->addVertex({{-1.0f, 0.0f, 0.0f}, {0.0f, 1.0f}});
        s_mesh->addVertex({{1.0f, 0.0f, 0.0f}, {1.0f, 1.0f}});
        s_mesh->addVertex({{1.0f, 2.0f, 0.0f}, {1.0f, 0.0f}});
        s_mesh->addVertex({{-1.0f, 2.0f, 0.0f}, {0.0f, 0.0f}});
        s_mesh->addIndex(0);
        s_mesh->addIndex(1);
        s_mesh->addIndex(2);
        s_mesh->addIndex(0);
        s_mesh->addIndex(2);
        s_mesh->addIndex(3);
        s_mesh->build(true);
    }

    if (!s_bindingLayout) {
        nvrhi::BindingLayoutDesc layoutDesc;
        layoutDesc.setVisibility(nvrhi::ShaderType::All);
        layoutDesc.addItem(nvrhi::BindingLayoutItem::StructuredBuffer_SRV(1));
        s_bindingLayout = device->createBindingLayout(layoutDesc);
    }

    nvrhi::InputLayoutHandle inputLayout = device->createInputLayout(
        Vertex::attributes.data(), uint32_t(Vertex::attributes.size()), s_vs->getHandle());

    nvrhi::GraphicsPipelineDesc pipelineDesc;
    pipelineDesc.setPrimType(nvrhi::PrimitiveType::TriangleList);
    pipelineDesc.renderState.depthStencilState.enableDepthTest();
    pipelineDesc.renderState.depthStencilState.enableDepthWrite();
    pipelineDesc.renderState.rasterState.cullMode = nvrhi::RasterCullMode::Back;
    pipelineDesc.setInputLayout(inputLayout).setVertexShader(s_vs->getHandle()).setPixelShader(s_ps->getHandle());
    pipelineDesc.addBindingLayout(m_sceneBindingSet->getLayout());
    pipelineDesc.addBindingLayout(s_bindingLayout);
    pipelineDesc.addBindingLayout(s_textureTable->getLayout());

    nvrhi::FramebufferInfo info;
    info.sampleCount = 1;
    info.sampleQuality = 0;
    info.depthFormat = nvrhi::Format::D32;
    info.addColorFormat(nvrhi::Format::RGBA8_UNORM);
    m_pipeline = device->createGraphicsPipeline(pipelineDesc, info);

    m_instanceBuffer = App::get()->getDeviceManager()->getStructuredBuffer(sizeof(InstanceData), INSTANCE_SIZE);

    nvrhi::BindingSetDesc setDesc;
    setDesc.addItem(nvrhi::BindingSetItem::StructuredBuffer_SRV(1, m_instanceBuffer.getHandle()));
    m_bindingSet = device->createBindingSet(setDesc, s_bindingLayout);
}

void InstanceGroup::draw(nvrhi::ICommandList* cmd, nvrhi::GraphicsState& state) {
    cmd->clearState();

    if(m_instances.size() != m_mobjs.size()) {
        m_instances.resize(m_mobjs.size());
    }

    for (size_t i = 0; i < m_mobjs.size(); i++) {
        MobjData& entry = m_mobjs[i];
        m_instances[i] = InstanceData{entry.m_comp->getGameObject()->getTransform().getGlobalMatrix(),
                          entry.m_comp->getSpriteIdx()};
    }

    m_instanceBuffer.write(cmd, m_instances.data(), sizeof(InstanceData) * m_mobjs.size());

    state.pipeline = m_pipeline;
    state.vertexBuffers = {{s_mesh->getVertexBuffer(), 0, 0}};
    state.indexBuffer = {s_mesh->getIndexBuffer(), nvrhi::Format::R32_UINT, 0};
    state.bindings = {m_sceneBindingSet, m_bindingSet, s_textureTable};
    cmd->setGraphicsState(state);
    nvrhi::DrawArguments args;
    args.setVertexCount(6);
    args.setInstanceCount(m_mobjs.size());
    cmd->drawIndexed(args);
}