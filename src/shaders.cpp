#include "shaders.hpp"
#include "engine/core/app.hpp"

static std::string s_baseShaderCode = R"(
#ifndef BINDING_HELPERS_HLSLI
#define BINDING_HELPERS_HLSLI

#if defined(SPIRV) || defined(TARGET_VULKAN) // Support old-style and new-style platform macros

#define VK_PUSH_CONSTANT [[vk::push_constant]]
#define VK_BINDING(reg,dset) [[vk::binding(reg,dset)]]
#define VK_DESCRIPTOR_SET(dset) ,space##dset
#define VK_IMAGE_FORMAT(format) [[vk::image_format(format)]]

// To use dual-source blending on Vulkan, a pixel shader must specify the same Location but different Index
// decorations for two outputs. In HLSL, that can only be achieved with explicit attributes.
// Use on the declarations of pixel shader outputs.
#define VK_LOCATION(loc) [[vk::location(loc)]]
#define VK_LOCATION_INDEX(loc,idx) [[vk::location(loc)]] [[vk::index(idx)]]

// Allows RWTexture2D<float4> to map to any compatible type
// see https://registry.khronos.org/vulkan/specs/latest/html/vkspec.html#formats-without-shader-storage-format
// shaderStorageImageWriteWithoutFormat and shaderStorageImageReadWithoutFormat 
#define VK_IMAGE_FORMAT_UNKNOWN [[vk::image_format("unknown")]]

#else

#define VK_PUSH_CONSTANT
#define VK_BINDING(reg,dset) 
#define VK_DESCRIPTOR_SET(dset)
#define VK_IMAGE_FORMAT(format)
#define VK_LOCATION(loc)
#define VK_LOCATION_INDEX(loc,idx)
#define VK_IMAGE_FORMAT_UNKNOWN

#endif

// Helper macro to expand the register and space macros before concatenating tokens.
// Declares a register space explicitly on DX12 and Vulkan, skips it on DX11.
#ifdef TARGET_D3D11
#define REGISTER_HELPER(TY,REG,SPACE) register(TY##REG)
#else
#define REGISTER_HELPER(TY,REG,SPACE) register(TY##REG, space##SPACE)
#endif

// Macros to declare bindings for various resource types in a cross-platform way
// using register and space indices coming from other preprocessor macros.
#define REGISTER_CBUFFER(reg,space) REGISTER_HELPER(b,reg,space)
#define REGISTER_SAMPLER(reg,space) REGISTER_HELPER(s,reg,space)
#define REGISTER_SRV(reg,space)     REGISTER_HELPER(t,reg,space)
#define REGISTER_UAV(reg,space)     REGISTER_HELPER(u,reg,space)

// Macro to declare a constant buffer in a cross-platform way, compatible with the VK_PUSH_CONSTANT attribute.
#ifdef TARGET_D3D11
#define DECLARE_CBUFFER(ty,name,reg,space) cbuffer c_##name : REGISTER_CBUFFER(reg,space) { ty name; }
#else
#define DECLARE_CBUFFER(ty,name,reg,space) ConstantBuffer<ty> name : REGISTER_CBUFFER(reg,space)
#endif

// Macro to declare a push constant block on Vulkan and a regular cbuffer on other platforms.
#define DECLARE_PUSH_CONSTANTS(ty,name,reg,space) VK_PUSH_CONSTANT DECLARE_CBUFFER(ty,name,reg,space)

#endif // BINDING_HELPERS_HLSLI

#pragma pack_matrix(column_major)

cbuffer SceneConstants : register(b0, space1) {
    float4x4 view;
    float4x4 proj;
};

struct ObjectConstants {
    float4x4 model;
};

DECLARE_PUSH_CONSTANTS(ObjectConstants, g_obj, 1, 1);

struct SectorData {
    uint lightLevel;
};
StructuredBuffer<SectorData> g_sectorBuf : register(t1);

void VSMain(
	float3 i_pos : POSITION,
    float2 i_uv : TEXCOORD0,
    uint i_sectorIdx : TEXCOORD1,
	out float4 o_pos : SV_Position,
	out float2 o_uv : TEXCOORD0,
    nointerpolation out uint o_sectorIdx : TEXCOORD1
) {
    o_pos = mul(proj, mul(view, mul(g_obj.model, float4(i_pos, 1))));
    o_uv = i_uv;
    o_sectorIdx = i_sectorIdx;
}

Texture2D g_texture : register(t0);
Texture2D g_palettes : register(t2, space1);
Texture2D g_colormaps : register(t3, space1);
SamplerState g_sampler : register(s0);

void PSMain(
	in float4 i_pos : SV_Position,
	in float2 i_uv : TEXCOORD0,
    nointerpolation in uint i_sectorIdx : TEXCOORD1,
	out float4 o_col : SV_Target0
) {
    float light = g_sectorBuf[NonUniformResourceIndex(i_sectorIdx)].lightLevel / 256.0f;
    float4 col = g_texture.Sample(g_sampler, i_uv);
    if (col.a == 0) discard;
    o_col = float4(col.r * light, col.g * light, col.b * light, col.a);
}
)";

static std::string s_instanceShaderCode = R"(
#pragma pack_matrix(column_major)

cbuffer SceneConstants : register(b0) {
    float4x4 view;
    float4x4 proj;
};

struct SData {
    float4x4 model;
    uint index;
    uint sectorIndex;
};
StructuredBuffer<SData> g_buf : register(t1, space1);

struct SectorData {
    uint lightLevel;
};
StructuredBuffer<SectorData> g_sectorBuf : register(t2, space1);

void VSMain(
	float3 i_pos : POSITION,
    float2 i_uv : TEXCOORD0,
    uint instanceID : SV_InstanceID,
	out float4 o_pos : SV_Position,
	out float2 o_uv : TEXCOORD0,
    nointerpolation out uint o_index : TEXCOORD1,
    nointerpolation out uint o_sectorIndex : TEXCOORD2
) {
    SData data = g_buf[instanceID];
    o_pos = mul(proj, mul(view, mul(data.model, float4(i_pos, 1))));
    o_uv = i_uv;
    o_index = data.index;
    o_sectorIndex = data.sectorIndex;
}

SamplerState g_sampler : register(s0);
Texture2D g_palettes : register(t3);
Texture2D g_colormaps : register(t4);
Texture2D g_textures[] : register(t0, space2);


void PSMain(
	in float4 i_pos : SV_Position,
	in float2 i_uv : TEXCOORD0,
    nointerpolation in uint i_index : TEXCOORD1,
    nointerpolation in uint i_sectorIndex : TEXCOORD2,
	out float4 o_col : SV_Target0
) {
    float light = g_sectorBuf[NonUniformResourceIndex(i_sectorIndex)].lightLevel / 256.0f;
    uint colormapIndex = g_textures[NonUniformResourceIndex(i_index)].Sample(g_sampler, i_uv);
    // uint paletteIndex = g_colormaps.Load(int3(colormapIndex, 0, 0));
    // float4 col = g_palettes.Load(int3(paletteIndex, 0, 0));
    // if(col.a == 0) discard;
    // o_col = float4(col.r * light, col.g * light, col.b * light, col.a);
    float lol = colormapIndex / 255.f;
    o_col = float4(lol, 1, 1, 1);
}
)";


std::shared_ptr<Shader> Shaders::getBaseVertexShader() {
    static std::shared_ptr<Shader> instance = App::get()->getAssetManager()->getShaderFromCode(s_baseShaderCode, "VSMain", ShaderType::Vertex, ShaderLanguage::HLSL);
    return instance;
}

std::shared_ptr<Shader> Shaders::getBasePixelShader() {
    static std::shared_ptr<Shader> instance = App::get()->getAssetManager()->getShaderFromCode(s_baseShaderCode, "PSMain", ShaderType::Pixel, ShaderLanguage::HLSL);
    return instance;
}

std::shared_ptr<Shader> Shaders::getInstanceVertexShader() {
    static std::shared_ptr<Shader> instance = App::get()->getAssetManager()->getShaderFromCode(s_instanceShaderCode, "VSMain", ShaderType::Vertex, ShaderLanguage::HLSL);
    return instance;
}

std::shared_ptr<Shader> Shaders::getInstancePixelShader() {
    static std::shared_ptr<Shader> instance = App::get()->getAssetManager()->getShaderFromCode(s_instanceShaderCode, "PSMain", ShaderType::Pixel, ShaderLanguage::HLSL);
    return instance;
}
