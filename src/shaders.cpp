#include "shaders.hpp"
#include "app.hpp"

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
#define DOOMLIGHTFACTOR 200.0

cbuffer SceneConstants : register(b0) {
    float4x4 view;
    float4x4 proj;
    float3 position;
    float3 right;
    uint palette;
    uint extraLight;
};

struct ObjectConstants {
    uint kind;
};

DECLARE_PUSH_CONSTANTS(ObjectConstants, g_obj, 1, 0);

struct SectorData {
    uint floorLightLevel;
    uint ceilingLightLevel;
    uint floorPic;
    uint ceilingPic;
    float baseFloorHeight;
    float baseCeilingHeight;
    float floorHeight;
    float ceilingHeight;
    float2 floorOffset;
    float2 ceilingOffset;
};
StructuredBuffer<SectorData> g_sectorBuf : register(t1);

struct SideData {
    uint topTexture;
    uint middleTexture;
    uint bottomTexture;
    float xOffset;
    float yOffset;
};
StructuredBuffer<SideData> g_sideBuf : register(t2);

Texture2D<uint> g_textures[] : register(t0, space1);

void VSMain(
	float3 i_pos : POSITION,
    float2 i_uv : TEXCOORD0,
    uint i_sectorIdx : TEXCOORD1,
    uint2 i_sideAndTextureIdx : TEXCOORD2,
	out float4 o_pos : SV_Position,
	out float2 o_uv : TEXCOORD0,
    nointerpolation out float o_lightLevel : TEXCOORD1,
    nointerpolation out uint o_textureIndex : TEXCOORD2
) {
    SectorData secData = g_sectorBuf[i_sectorIdx];

    float3 pos = i_pos;
    float2 uvs = i_uv;

    uint lightLevel = secData.floorLightLevel;
    uint textureIndex = 0;

    if(g_obj.kind == 1) { // floor
        float delta = secData.floorHeight - secData.baseFloorHeight;
        pos.y += delta;
        uvs += secData.floorOffset;
        textureIndex = secData.floorPic;
    }
    else if(g_obj.kind == 2) { // ceiling
        float delta = secData.ceilingHeight - secData.baseCeilingHeight;
        pos.y += delta;
        uvs += secData.ceilingOffset;
        lightLevel = secData.ceilingLightLevel;
        textureIndex = secData.ceilingPic;
    }
    else {
        SideData sideData = g_sideBuf[i_sideAndTextureIdx.x];
        if(i_sideAndTextureIdx.y == 0) textureIndex = sideData.topTexture;
        else if(i_sideAndTextureIdx.y == 1) textureIndex = sideData.middleTexture;
        else textureIndex = sideData.bottomTexture;
        uvs.x += sideData.xOffset;
        uvs.y += sideData.yOffset;
    }

    lightLevel += extraLight;

    uint2 texSize;
    g_textures[NonUniformResourceIndex(textureIndex)].GetDimensions(texSize.x, texSize.y);
    uvs /= texSize;

    o_pos = mul(proj, mul(view, float4(pos, 1)));
    o_uv = uvs;
    o_lightLevel = lightLevel / 256.f;
    o_textureIndex = textureIndex;
}

Texture2D g_palettes : register(t3);
Texture2D<uint> g_colormaps : register(t4);

float indexLight(float z, float lightlevel) {
    float L = floor(63.0 * lightlevel + 0.5);
    float min_L = clamp(36.0 - L, 0.0, 31.0);
    return clamp(59.0 + DOOMLIGHTFACTOR - L - DOOMLIGHTFACTOR / max(0.0, z), min_L, 31.0);
}

uint indexColor(float2 uv, uint index) {
    uint2 texSize;
    g_textures[NonUniformResourceIndex(index)].GetDimensions(texSize.x, texSize.y);
    uint2 pixel = uint2(uv * texSize);
    uint colormapValue = g_textures[NonUniformResourceIndex(index)].Load(int3(pixel, 0));
    bool transparent = (colormapValue & 0x100) == 0;
    if(transparent) discard;
    return colormapValue & 0xFF;
}

float4 indexRGB(uint colorIndex, float lightIndex) {
    uint li = uint(clamp(floor(lightIndex + 0.5), 0.0, 31.0));
    uint paletteIndex = g_colormaps.Load(int3(colorIndex, li, 0));
    return g_palettes.Load(int3(paletteIndex, palette, 0));
}

float linearizeDepth(float z, float nearZ, float farZ)
{
    return nearZ / (farZ - z * (farZ - nearZ));
}

void PSMain(
	in float4 i_pos : SV_Position,
	in float2 i_uv : TEXCOORD0,
    nointerpolation in float i_lightLevel : TEXCOORD1,
    nointerpolation in uint i_textureIndex : TEXCOORD2,
	out float4 o_col : SV_Target0
) {
    float2 uvs = i_uv;
    float lightLevel = i_lightLevel;
    float light = indexLight(linearizeDepth(i_pos.z, 0.01f, 1.f), lightLevel);
    uint colormapIndex = indexColor(frac(uvs), i_textureIndex);
    o_col = indexRGB(colormapIndex, light);
}
)";

static std::string s_instanceShaderCode = R"(
#pragma pack_matrix(column_major)
#define DOOMLIGHTFACTOR 200.0

cbuffer SceneConstants : register(b0) {
    float4x4 view;
    float4x4 proj;
    float3 position;
    float3 right;
    uint palette;
    uint extraLight;
};

struct SData {
    float3 position;
    uint index;
    uint sectorIndex;
    uint leftOffset;
    uint topOffset;
    bool flip;
};
StructuredBuffer<SData> g_buf : register(t1, space1);

struct SectorData {
    uint floorLightLevel;
    uint ceilingLightLevel;
    uint floorPic;
    uint ceilingPic;
    float baseFloorHeight;
    float baseCeilingHeight;
    float floorHeight;
    float ceilingHeight;
    float2 floorOffset;
    float2 ceilingOffset;
};
StructuredBuffer<SectorData> g_sectorBuf : register(t2, space1);

Texture2D<uint> g_textures[] : register(t0, space2);

void VSMain(
	float3 i_pos : POSITION,
    float2 i_uv : TEXCOORD0,
    uint instanceID : SV_InstanceID,
	out float4 o_pos : SV_Position,
	out float2 o_uv : TEXCOORD0,
    nointerpolation out uint o_index : TEXCOORD1,
    nointerpolation out float o_lightLevel : TEXCOORD2
) {
    SData data = g_buf[instanceID];

    uint2 texSize;
    g_textures[NonUniformResourceIndex(data.index)].GetDimensions(texSize.x, texSize.y);
    
    float x = i_pos.x * texSize.x - data.leftOffset;
    float y = i_pos.y * texSize.y + data.topOffset;

    float3 worldPos =
        data.position +
        right * x +
        float3(0,1,0) * y;

    o_pos = mul(proj, mul(view, float4(worldPos, 1)));
    o_uv = data.flip ? float2(1.f - i_uv.x, i_uv.y) : i_uv;
    o_index = data.index;
    o_lightLevel = (g_sectorBuf[data.sectorIndex].floorLightLevel + extraLight) / 256.0f;
}

Texture2D g_palettes : register(t3);
Texture2D<uint> g_colormaps : register(t4);

float indexLight(float z, float lightlevel) {
    float L = floor(63.0 * lightlevel + 0.5);
    float min_L = clamp(36.0 - L, 0.0, 31.0);
    return clamp(59.0 + DOOMLIGHTFACTOR - L - DOOMLIGHTFACTOR / max(0.0, z), min_L, 31.0);
}

uint indexColor(float2 uv, uint index) {
    uint2 texSize;
    g_textures[NonUniformResourceIndex(index)].GetDimensions(texSize.x, texSize.y);
    uint2 pixel = uint2(uv * texSize);
    uint colormapValue = g_textures[NonUniformResourceIndex(index)].Load(int3(pixel, 0));
    bool transparent = (colormapValue & 0x100) == 0;
    if(transparent) discard;
    return colormapValue & 0xFF;
}

float4 indexRGB(uint colorIndex, float lightIndex) {
    uint li = uint(clamp(floor(lightIndex + 0.5), 0.0, 31.0));
    uint paletteIndex = g_colormaps.Load(int3(colorIndex, li, 0));
    return g_palettes.Load(int3(paletteIndex, palette, 0));
}

float linearizeDepth(float z, float nearZ, float farZ)
{
    return nearZ / (farZ - z * (farZ - nearZ));
}

void PSMain(
	in float4 i_pos : SV_Position,
	in float2 i_uv : TEXCOORD0,
    nointerpolation in uint i_index : TEXCOORD1,
    nointerpolation in float i_lightLevel : TEXCOORD2,
	out float4 o_col : SV_Target0
) {
    float light = indexLight(linearizeDepth(i_pos.z, 0.01f, 1.f), i_lightLevel);
    uint colormapIndex = indexColor(frac(i_uv), i_index);
    o_col = indexRGB(colormapIndex, light);
}
)";

static std::string s_skyShaderCode = R"(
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

#define DOOM_SKY_WIDTH 256.0
#define DOOM_SKY_HEIGHT 128.0
#define TILED_BAND_SIZE 1.f
#define PI 3.14159265358

cbuffer SceneConstants : register(b0) {
    float4x4 view;
    float4x4 proj;
    float3 cameraPosition;
    float3 cameraRight;
    uint palette;
};

struct ObjectConstants {
    uint32_t kind;
};

DECLARE_PUSH_CONSTANTS(ObjectConstants, g_obj, 1, 0);

struct SectorData {
    uint floorLightLevel;
    uint ceilingLightLevel;
    uint floorPic;
    uint ceilingPic;
    float baseFloorHeight;
    float baseCeilingHeight;
    float floorHeight;
    float ceilingHeight;
    float2 floorOffset;
    float2 ceilingOffset;
};
StructuredBuffer<SectorData> g_sectorBuf : register(t1);

struct SideData {
    uint topTexture;
    uint middleTexture;
    uint bottomTexture;
    float xOffset;
    float yOffset;
};
StructuredBuffer<SideData> g_sideBuf : register(t2);

void VSMain(
	float3 i_pos : POSITION,
    float2 i_uv : TEXCOORD0,
    uint i_sectorIdx : TEXCOORD1,
    uint2 i_sideAndTextureIdx : TEXCOORD2,
	out float4 o_pos : SV_Position,
    nointerpolation out float2 o_r : TEXCOORD0,
    out float4 o_p : TEXCOORD1,
    nointerpolation out uint o_textureIndex : TEXCOORD2
) {
    SectorData secData = g_sectorBuf[i_sectorIdx];

    float3 pos = i_pos;

    if(g_obj.kind == 3) {// skyWall
        SideData sideData = g_sideBuf[i_sideAndTextureIdx.x];
        if(i_sideAndTextureIdx.y == 0) o_textureIndex = sideData.topTexture;
        else if(i_sideAndTextureIdx.y == 1) o_textureIndex = sideData.middleTexture;
        else o_textureIndex = sideData.bottomTexture;
    }
    else if(g_obj.kind == 4) { // skyFloor
        float delta = secData.floorHeight - secData.baseFloorHeight;
        pos.y += delta;
        o_textureIndex = secData.floorPic;
    }
    else if(g_obj.kind == 5) { // skyCeiling
        float delta = secData.ceilingHeight - secData.baseCeilingHeight;
        pos.y += delta;
        o_textureIndex = secData.ceilingPic;
    }

    float4x4 transform = mul(proj, view);
    float4 forward = float4(
        transform[0][2],
        transform[1][2],
        transform[2][2],
        transform[3][2]
    );
    o_r = float2(atan2(forward.x, forward.z), forward.y / forward.w);
    o_p = mul(transform, float4(pos, 1));
    o_pos = o_p;
}

Texture2D g_palettes : register(t3);
Texture2D<uint> g_colormaps : register(t4);
Texture2D<uint> g_textures[] : register(t0, space1);

uint indexColor(float2 uv, uint index, uint2 texSize) {
    uint2 pixel = uint2(uv * texSize);
    uint colormapValue = g_textures[NonUniformResourceIndex(index)].Load(int3(pixel, 0));
    // bool transparent = (colormapValue & 0x100) == 0;
    // if(transparent) discard;
    return colormapValue & 0xFF;
}

float4 indexRGB(uint colorIndex) {
    uint li = 0;
    uint paletteIndex = g_colormaps.Load(int3(colorIndex, li, 0));
    return g_palettes.Load(int3(paletteIndex, palette, 0));
}

float mod(float x, float y)
{
    return x - y * floor(x / y);
}

float2 calculateUVs(float4 p, float2 r, uint2 texSize)
{
    float2 uv = float2(p.x, p.y) / p.w * float2(1, -1);

    float skyScaleX = DOOM_SKY_WIDTH / float(texSize.x);
    float skyScaleY = DOOM_SKY_HEIGHT / float(texSize.y);

    float skyOffsetY = 1.0 - skyScaleY;

    uv.x -= 4.0 * r.x / PI;
    uv.y += 1.0 + r.y;

    uv.x *= skyScaleX;
    uv.y = skyOffsetY + uv.y * skyScaleY;

    if (uv.y < 0.0) {
        uv.y = abs(
            mod(
                -uv.y + TILED_BAND_SIZE,
                TILED_BAND_SIZE * 2.0
            ) - TILED_BAND_SIZE
        );
    }
    else if (uv.y >= 2.0) {
        uv.y = abs(
            mod(
                uv.y - 2.0 + TILED_BAND_SIZE,
                TILED_BAND_SIZE * 2.0
            ) - TILED_BAND_SIZE
        );
    }
    else if (uv.y >= 1.0) {
        uv.y = 1.0 - uv.y;
    }
    
    return uv;
}


void PSMain(
	in float4 i_pos : SV_Position,
    nointerpolation in float2 i_r : TEXCOORD0,
    in float4 i_p : TEXCOORD1,
    nointerpolation in uint i_textureIndex : TEXCOORD2,
	out float4 o_col : SV_Target0
) {
    uint2 texSize;
    g_textures[NonUniformResourceIndex(i_textureIndex)].GetDimensions(texSize.x, texSize.y);

    float2 uvs = calculateUVs(i_p, i_r, texSize);
    uint colormapIndex = indexColor(frac(uvs), i_textureIndex, texSize);
    o_col = indexRGB(colormapIndex);
}
)";

static std::string s_pspriteShaderCode = R"(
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
#define DOOMLIGHTFACTOR 200.0

cbuffer SceneConstants : register(b0) {
    float4x4 view;
    float4x4 proj;
    float3 position;
    float3 right;
    uint palette;
};

struct ObjectConstants {
    float4 position;
    uint texture;
    uint sector;
};

DECLARE_PUSH_CONSTANTS(ObjectConstants, g_obj, 1, 0);

struct SectorData {
    uint floorLightLevel;
    uint ceilingLightLevel;
    uint floorPic;
    uint ceilingPic;
    float baseFloorHeight;
    float baseCeilingHeight;
    float floorHeight;
    float ceilingHeight;
    float2 floorOffset;
    float2 ceilingOffset;
};
StructuredBuffer<SectorData> g_sectorBuf : register(t1);

Texture2D<uint> g_textures[] : register(t0, space1);

void VSMain(
    uint vertexID : SV_VertexID,
	float3 i_pos : POSITION,
    float2 i_uv : TEXCOORD0,
	out float4 o_pos : SV_Position,
	out float2 o_uv : TEXCOORD0,
    nointerpolation out float o_lightLevel : TEXCOORD1
) {
    SectorData secData = g_sectorBuf[g_obj.sector];
    uint lightLevel = secData.floorLightLevel;

    float2 pos;
    float4 vtPos = g_obj.position;

    switch(vertexID)
    {
        case 0:
            pos = float2(vtPos.x, vtPos.w);
            break;

        case 1:
            pos = float2(vtPos.y, vtPos.w);
            break;

        case 2:
            pos = float2(vtPos.y, vtPos.z);
            break;

        default:
            pos = float2(vtPos.x, vtPos.z);
            break;
    }

    o_pos = float4(pos, 0, 1);
    o_uv = i_uv;
    o_lightLevel = lightLevel / 256.f;
}

Texture2D g_palettes : register(t2);
Texture2D<uint> g_colormaps : register(t3);

float indexLight(float z, float lightlevel) {
    float L = floor(63.0 * lightlevel + 0.5);
    float min_L = clamp(36.0 - L, 0.0, 31.0);
    return clamp(59.0 + DOOMLIGHTFACTOR - L - DOOMLIGHTFACTOR / max(0.0, z), min_L, 31.0);
}

uint indexColor(float2 uv, uint index) {
    uint2 texSize;
    g_textures[NonUniformResourceIndex(index)].GetDimensions(texSize.x, texSize.y);
    uint2 pixel = uint2(uv * texSize);
    uint colormapValue = g_textures[NonUniformResourceIndex(index)].Load(int3(pixel, 0));
    bool transparent = (colormapValue & 0x100) == 0;
    if(transparent) discard;
    return colormapValue & 0xFF;
}

float4 indexRGB(uint colorIndex, float lightIndex) {
    uint li = uint(clamp(floor(lightIndex + 0.5), 0.0, 31.0));
    uint paletteIndex = g_colormaps.Load(int3(colorIndex, li, 0));
    return g_palettes.Load(int3(paletteIndex, palette, 0));
}

float linearizeDepth(float z, float nearZ, float farZ)
{
    return nearZ / (farZ - z * (farZ - nearZ));
}

void PSMain(
	in float4 i_pos : SV_Position,
	in float2 i_uv : TEXCOORD0,
    nointerpolation in float i_lightLevel : TEXCOORD1,
	out float4 o_col : SV_Target0
) {
    float2 uvs = i_uv;
    float lightLevel = i_lightLevel;
    float light = indexLight(linearizeDepth(i_pos.z, 0.01f, 1.f), lightLevel);
    uint colormapIndex = indexColor(frac(uvs), g_obj.texture);
    o_col = indexRGB(colormapIndex, light);
}
)";

static std::string s_tranShaderCode = R"(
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
#define DOOMLIGHTFACTOR 200.0

cbuffer SceneConstants : register(b0) {
    float4x4 view;
    float4x4 proj;
    float3 position;
    float3 right;
    uint palette;
    uint extraLight;
};

struct SectorData {
    uint floorLightLevel;
    uint ceilingLightLevel;
    uint floorPic;
    uint ceilingPic;
    float baseFloorHeight;
    float baseCeilingHeight;
    float floorHeight;
    float ceilingHeight;
    float2 floorOffset;
    float2 ceilingOffset;
};
StructuredBuffer<SectorData> g_sectorBuf : register(t0);

struct SideData {
    uint topTexture;
    uint middleTexture;
    uint bottomTexture;
    float xOffset;
    float yOffset;
};
StructuredBuffer<SideData> g_sideBuf : register(t1);

Texture2D<uint> g_textures[] : register(t0, space1);

void VSMain(
	float3 i_pos : POSITION,
    float2 i_uv : TEXCOORD0,
    uint i_sectorIdx : TEXCOORD1,
    uint2 i_sideAndTextureIdx : TEXCOORD2,
	out float4 o_pos : SV_Position,
	out float2 o_uv : TEXCOORD0,
    nointerpolation out float o_lightLevel : TEXCOORD1,
    nointerpolation out uint o_textureIndex : TEXCOORD2
) {
    SectorData secData = g_sectorBuf[i_sectorIdx];

    float3 pos = i_pos;
    float2 uvs = i_uv;

    uint lightLevel = secData.floorLightLevel;
    uint textureIndex = 0;

    SideData sideData = g_sideBuf[i_sideAndTextureIdx.x];
    if(i_sideAndTextureIdx.y == 0) textureIndex = sideData.topTexture;
    else if(i_sideAndTextureIdx.y == 1) textureIndex = sideData.middleTexture;
    else textureIndex = sideData.bottomTexture;
    uvs.x += sideData.xOffset;
    uvs.y += sideData.yOffset;

    lightLevel += extraLight;

    uint2 texSize;
    g_textures[NonUniformResourceIndex(textureIndex)].GetDimensions(texSize.x, texSize.y);
    uvs /= texSize;

    o_pos = mul(proj, mul(view, float4(pos, 1)));
    o_uv = uvs;
    o_lightLevel = lightLevel / 256.f;
    o_textureIndex = textureIndex;
}

Texture2D g_palettes : register(t2);
Texture2D<uint> g_colormaps : register(t3);

float indexLight(float z, float lightlevel) {
    float L = floor(63.0 * lightlevel + 0.5);
    float min_L = clamp(36.0 - L, 0.0, 31.0);
    return clamp(59.0 + DOOMLIGHTFACTOR - L - DOOMLIGHTFACTOR / max(0.0, z), min_L, 31.0);
}

uint indexColor(float2 uv, uint index) {
    uint2 texSize;
    g_textures[NonUniformResourceIndex(index)].GetDimensions(texSize.x, texSize.y);
    uint2 pixel = uint2(uv * texSize);
    uint colormapValue = g_textures[NonUniformResourceIndex(index)].Load(int3(pixel, 0));
    bool transparent = (colormapValue & 0x100) == 0;
    if(transparent) discard;
    return colormapValue & 0xFF;
}

float4 indexRGB(uint colorIndex, float lightIndex) {
    uint li = uint(clamp(floor(lightIndex + 0.5), 0.0, 31.0));
    uint paletteIndex = g_colormaps.Load(int3(colorIndex, li, 0));
    return g_palettes.Load(int3(paletteIndex, palette, 0));
}

float linearizeDepth(float z, float nearZ, float farZ)
{
    return nearZ / (farZ - z * (farZ - nearZ));
}

void PSMain(
	in float4 i_pos : SV_Position,
	in float2 i_uv : TEXCOORD0,
    nointerpolation in float i_lightLevel : TEXCOORD1,
    nointerpolation in uint i_textureIndex : TEXCOORD2,
	out float4 o_accum : SV_Target0,
	out float4 o_reveal : SV_Target1
) {
    float2 uvs = i_uv;
    float lightLevel = i_lightLevel;
    float light = indexLight(linearizeDepth(i_pos.z, 0.01f, 1.f), lightLevel);
    uint colormapIndex = indexColor(frac(uvs), i_textureIndex);
    float4 color = indexRGB(colormapIndex, light);

    const float alpha = 0.66f;

    o_accum = float4(color.rgb * alpha, alpha);
    o_reveal = float4(0.0, 0.0, 0.0, alpha);
}
)";

std::shared_ptr<Shader> Shaders::getBaseVertexShader() {
    static std::shared_ptr<Shader> instance = App::get()->getAssetManager()->getShaderFromCode(
        s_baseShaderCode, "VSMain", ShaderType::Vertex, ShaderLanguage::HLSL);
    return instance;
}

std::shared_ptr<Shader> Shaders::getBasePixelShader() {
    static std::shared_ptr<Shader> instance = App::get()->getAssetManager()->getShaderFromCode(
        s_baseShaderCode, "PSMain", ShaderType::Pixel, ShaderLanguage::HLSL);
    return instance;
}

std::shared_ptr<Shader> Shaders::getInstanceVertexShader() {
    static std::shared_ptr<Shader> instance = App::get()->getAssetManager()->getShaderFromCode(
        s_instanceShaderCode, "VSMain", ShaderType::Vertex, ShaderLanguage::HLSL);
    return instance;
}

std::shared_ptr<Shader> Shaders::getInstancePixelShader() {
    static std::shared_ptr<Shader> instance = App::get()->getAssetManager()->getShaderFromCode(
        s_instanceShaderCode, "PSMain", ShaderType::Pixel, ShaderLanguage::HLSL);
    return instance;
}

std::shared_ptr<Shader> Shaders::getSkyVertexShader() {
    static std::shared_ptr<Shader> instance = App::get()->getAssetManager()->getShaderFromCode(
        s_skyShaderCode, "VSMain", ShaderType::Vertex, ShaderLanguage::HLSL);
    return instance;
}

std::shared_ptr<Shader> Shaders::getSkyPixelShader() {
    static std::shared_ptr<Shader> instance = App::get()->getAssetManager()->getShaderFromCode(
        s_skyShaderCode, "PSMain", ShaderType::Pixel, ShaderLanguage::HLSL);
    return instance;
}

std::shared_ptr<Shader> Shaders::getPspriteVertexShader() {
    static std::shared_ptr<Shader> instance = App::get()->getAssetManager()->getShaderFromCode(
        s_pspriteShaderCode, "VSMain", ShaderType::Vertex, ShaderLanguage::HLSL);
    return instance;
}

std::shared_ptr<Shader> Shaders::getPspritePixelShader() {
    static std::shared_ptr<Shader> instance = App::get()->getAssetManager()->getShaderFromCode(
        s_pspriteShaderCode, "PSMain", ShaderType::Pixel, ShaderLanguage::HLSL);
    return instance;
}

std::shared_ptr<Shader> Shaders::getTranVertexShader() {
    static std::shared_ptr<Shader> instance = App::get()->getAssetManager()->getShaderFromCode(
        s_tranShaderCode, "VSMain", ShaderType::Vertex, ShaderLanguage::HLSL);
    return instance;
}

std::shared_ptr<Shader> Shaders::getTranPixelShader() {
    static std::shared_ptr<Shader> instance = App::get()->getAssetManager()->getShaderFromCode(
        s_tranShaderCode, "PSMain", ShaderType::Pixel, ShaderLanguage::HLSL);
    return instance;
}