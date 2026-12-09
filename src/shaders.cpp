#include "shaders.hpp"
#include "app.hpp"

const std::string& Shaders::getCodeHeader() {
    static std::string s_codeHeader = R"(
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
)";
    return s_codeHeader;
}

static std::string s_baseShaderCode = Shaders::getCodeHeader() + R"(
#pragma pack_matrix(column_major)
#define DOOMLIGHTFACTOR 200.0

cbuffer SceneConstants : register(b0) {
    float4x4 view;
    float4x4 proj;
    float3 position;
    float3 right;
    uint palette;
    uint extraLight;
    uint colormapOverride;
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

struct TextureInfo {
    uint2 size;
};
StructuredBuffer<TextureInfo> g_textureInfo : register(t5);

Texture2D<uint> g_textures[] : register(t0, space1);

void VSMain(
	float3 i_pos : POSITION,
    float2 i_uv : TEXCOORD0,
    uint i_sectorIdx : TEXCOORD1,
    uint2 i_sideAndTextureIdx : TEXCOORD2,
	out float4 o_pos : SV_Position,
	out float2 o_uv : TEXCOORD0,
    nointerpolation out float o_lightLevel : TEXCOORD1,
    nointerpolation out uint o_textureIndex : TEXCOORD2,
    nointerpolation out uint o_slot : TEXCOORD3,
    nointerpolation out float o_planeHeight : TEXCOORD4,
    out float3 o_worldPos : TEXCOORD5
) {
    SectorData secData = g_sectorBuf[i_sectorIdx];

    float3 pos = i_pos;
    float2 uvs = i_uv;

    uint lightLevel = secData.floorLightLevel;
    uint textureIndex = 0;
    float planeHeight = 0;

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
        uint slot = i_sideAndTextureIdx.y;
        if(slot == 4) {
            textureIndex = secData.floorPic;
            planeHeight = secData.floorHeight;
            uvs = secData.floorOffset;
        } else if(slot == 5) {
            textureIndex = secData.ceilingPic;
            planeHeight = secData.ceilingHeight;
            lightLevel = secData.ceilingLightLevel;
            uvs = secData.ceilingOffset;
        }
        else {
            if(slot == 0) textureIndex = sideData.topTexture;
            else if(slot == 3) textureIndex = sideData.bottomTexture;
            else textureIndex = sideData.middleTexture;
            uvs.x += sideData.xOffset;
            if(i_sideAndTextureIdx.y != 2) uvs.y += sideData.yOffset;
        }
    }

    lightLevel += extraLight;

    uvs /= g_textureInfo[NonUniformResourceIndex(textureIndex)].size;

    o_pos = mul(proj, mul(view, float4(pos, 1)));
    o_worldPos = pos;
    o_uv = uvs;
    o_lightLevel = lightLevel / 256.f;
    o_textureIndex = textureIndex;
    o_slot = i_sideAndTextureIdx.y;
    o_planeHeight = planeHeight;
}

Texture2D g_palettes : register(t3);
Texture2D<uint> g_colormaps : register(t4);

float indexLight(float z, float lightlevel) {
    float L = floor(63.0 * lightlevel + 0.5);
    float min_L = clamp(36.0 - L, 0.0, 31.0);
    return clamp(59.0 + DOOMLIGHTFACTOR - L - DOOMLIGHTFACTOR / max(0.0, z), min_L, 31.0);
}

uint indexColor(uint2 pixel, uint index, bool isMid) {
    uint colormapValue = g_textures[NonUniformResourceIndex(index)].Load(int3(pixel, 0));
    bool transparent = (colormapValue & 0x100) == 0;
    if(transparent && isMid) discard;
    return colormapValue & 0xFF;
}

float4 indexRGB(uint colorIndex, uint lightIndex) {
    uint paletteIndex = g_colormaps.Load(int3(colorIndex, lightIndex, 0));
    return g_palettes.Load(int3(paletteIndex, palette, 0));
}

float linearizeDepth(float z, float nearZ, float farZ) {
    return 1.0 / (1.0 + 99.0 * z);
}

void PSMain(
	in float4 i_pos : SV_Position,
	in float2 i_uv : TEXCOORD0,
    nointerpolation in float i_lightLevel : TEXCOORD1,
    nointerpolation in uint i_textureIndex : TEXCOORD2,
    nointerpolation in uint i_slot : TEXCOORD3,
    nointerpolation in float i_planeHeight : TEXCOORD4,
    in float3 i_worldPos : TEXCOORD5,
	out float4 o_col : SV_Target0
) {
    uint2 pixel = uint2(frac(i_uv) * g_textureInfo[NonUniformResourceIndex(i_textureIndex)].size);
    float lightZ = i_pos.z;

    if(i_slot == 4 || i_slot == 5) {
        bool wrongSide = i_slot == 4 ? position.y < i_planeHeight : position.y > i_planeHeight;
        float3 dir = i_worldPos - position;
        if(wrongSide || abs(dir.y) < 1e-5) discard;
        float t = (i_planeHeight - position.y) / dir.y;
        float2 xz = position.xz + t * dir.xz;
        uint2 size = g_textureInfo[NonUniformResourceIndex(i_textureIndex)].size;
        pixel = uint2(frac(xz / size + i_uv) * size);
        float3 p = float3(xz.x, i_planeHeight, xz.y);
        float4 c = mul(proj, mul(view, float4(p, 1)));
        lightZ = c.z / c.w;
    }

    uint li = colormapOverride;
    if(li == 0) {
        float lightLevel = i_lightLevel;
        float light = indexLight(linearizeDepth(lightZ, 0.01f, 1.f), lightLevel);
        li = uint(clamp(floor(light + 0.5), 0.0, 31.0));
    }
    uint colormapIndex = indexColor(pixel, i_textureIndex, i_slot == 2);
    o_col = indexRGB(colormapIndex, li);
}
)";

static std::string s_instanceShaderCode = R"(
#pragma pack_matrix(column_major)
#define DOOMLIGHTFACTOR 200.0
#define FULLBRIGHT -1.f
#define PI 3.14159265358
#define FLAG_FULLBRIGHT (1 << 0)
#define FLAG_VERTOFFSET (1 << 1)
#define ANG45 (0x20000000)
#define ANG180 (0x80000000)

cbuffer SceneConstants : register(b0) {
    float4x4 view;
    float4x4 proj;
    float3 position;
    float3 right;
    uint palette;
    uint extraLight;
    uint colormapOverride;
};

struct SData {
    float3 position;
    uint index;
    uint sectorIndex;
    uint angleInt;
    uint flags;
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

struct SpriteFrame {
    uint idx[16];
    uint flip;
    int rotate;
};
StructuredBuffer<SpriteFrame> g_spriteFrames : register(t6, space1);

struct SpriteData {
    uint width;
    uint height;
    uint leftOffset;
    uint topOffset;
};
StructuredBuffer<SpriteData> g_spriteData : register(t7, space1);

Texture2D<uint> g_textures[] : register(t0, space2);

static const float RAD_TO_BAM = 683565275.5764315f; // 4294967296.0f / (2.0f * PI)
static const int ROT_BASE_OFFSET = (ANG45 / 2) * 9;
static const int ROT_ALT_OFFSET  = (ANG45 / 2) * 9 - (ANG180 / 16);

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
    SpriteFrame frame = g_spriteFrames[data.index];

    uint rot = 0;
    if (frame.rotate) {
        float2 dir = data.position.xz - position.xz;
        float viewAngle = atan2(dir.y, dir.x);
        int ang = (int)(viewAngle * RAD_TO_BAM);
        
        int offset = (frame.idx[0] == frame.idx[1]) ? ROT_BASE_OFFSET : ROT_ALT_OFFSET;
        rot = (ang - data.angleInt + offset) >> 28;
    }

    uint spriteIndex = frame.idx[rot];
    bool flip = (frame.flip & (1 << rot)) != 0;

    SpriteData spriteData = g_spriteData[spriteIndex];

    float x = i_pos.x * spriteData.width - spriteData.leftOffset;
    float y = i_pos.y * spriteData.height + spriteData.topOffset;

    float y1 = spriteData.topOffset;
    float y2 = y1 - spriteData.height;
    bool applyOffset = (y2 < 0.0f) && (y2 >= -10.f) && ((data.flags & FLAG_VERTOFFSET) != 0);
    float3 offset = float3(0, applyOffset ? -y2 : 0.f, 0);
    
    float3 worldPos = data.position + (offset) + right * x + float3(0,1,0) * y;

    o_pos = mul(proj, mul(view, float4(worldPos, 1)));
    o_uv = flip ? float2(1.f - i_uv.x, i_uv.y) : i_uv;
    o_index = spriteIndex;
    o_lightLevel = (data.flags & FLAG_FULLBRIGHT) ? FULLBRIGHT : (g_sectorBuf[data.sectorIndex].floorLightLevel + extraLight) / 256.0f;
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

float4 indexRGB(uint colorIndex, uint li) {
    uint paletteIndex = g_colormaps.Load(int3(colorIndex, li, 0));
    return g_palettes.Load(int3(paletteIndex, palette, 0));
}

float linearizeDepth(float z, float nearZ, float farZ) {
    return 1.0 / (1.0 + 99.0 * z);
}

void PSMain(
	in float4 i_pos : SV_Position,
	in float2 i_uv : TEXCOORD0,
    nointerpolation in uint i_index : TEXCOORD1,
    nointerpolation in float i_lightLevel : TEXCOORD2,
	out float4 o_col : SV_Target0
) {
    uint li = colormapOverride;
    if(li == 0) {
        float light = i_lightLevel == FULLBRIGHT ? 0.0 : indexLight(linearizeDepth(i_pos.z, 0.01f, 1.f), i_lightLevel);
        li = uint(clamp(floor(light + 0.5), 0.0, 31.0));
    }
    uint colormapIndex = indexColor(frac(i_uv), i_index);
    o_col = indexRGB(colormapIndex, li);
}
)";

static std::string s_fuzzShaderCode = Shaders::getCodeHeader() + R"(
#pragma pack_matrix(column_major)
#define DOOMLIGHTFACTOR 200.0
#define FULLBRIGHT -1.f
#define PI 3.14159265358
#define FLAG_FULLBRIGHT (1 << 0)
#define FLAG_VERTOFFSET (1 << 1)
#define ANG45 (0x20000000)
#define ANG180 (0x80000000)

cbuffer SceneConstants : register(b0) {
    float4x4 view;
    float4x4 proj;
    float3 position;
    float3 right;
    uint palette;
    uint extraLight;
    uint colormapOverride;
};

struct SData {
    float3 position;
    uint index;
    uint sectorIndex;
    uint angleInt;
    uint flags;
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

struct SpriteFrame {
    uint idx[16];
    uint flip;
    int rotate;
};
StructuredBuffer<SpriteFrame> g_spriteFrames : register(t6, space1);

struct SpriteData {
    uint width;
    uint height;
    uint leftOffset;
    uint topOffset;
};
StructuredBuffer<SpriteData> g_spriteData : register(t7, space1);

struct FuzzConstants {
    float ratio;
    float seed;
};
DECLARE_PUSH_CONSTANTS(FuzzConstants, g_obj, 1, 2);

Texture2D<uint> g_textures[] : register(t0, space3);

static const float RAD_TO_BAM = 683565275.5764315f; // 4294967296.0f / (2.0f * PI)
static const int ROT_BASE_OFFSET = (ANG45 / 2) * 9;
static const int ROT_ALT_OFFSET  = (ANG45 / 2) * 9 - (ANG180 / 16);

void VSMain(
	float3 i_pos : POSITION,
    float2 i_uv : TEXCOORD0,
    uint instanceID : SV_InstanceID,
	out float4 o_pos : SV_Position,
	out float2 o_uv : TEXCOORD0,
    nointerpolation out uint o_index : TEXCOORD1
) {
    SData data = g_buf[instanceID];
    SpriteFrame frame = g_spriteFrames[data.index];

    uint rot = 0;
    if (frame.rotate) {
        float2 dir = data.position.xz - position.xz;
        float viewAngle = atan2(dir.y, dir.x);
        int ang = (int)(viewAngle * RAD_TO_BAM);
        
        int offset = (frame.idx[0] == frame.idx[1]) ? ROT_BASE_OFFSET : ROT_ALT_OFFSET;
        rot = (ang - data.angleInt + offset) >> 28;
    }

    uint spriteIndex = frame.idx[rot];
    bool flip = (frame.flip & (1 << rot)) != 0;

    SpriteData spriteData = g_spriteData[spriteIndex];

    float x = i_pos.x * spriteData.width - spriteData.leftOffset;
    float y = i_pos.y * spriteData.height + spriteData.topOffset;

    float y1 = spriteData.topOffset;
    float y2 = y1 - spriteData.height;
    bool applyOffset = (y2 < 0.0f) && (y2 >= -10.f) && ((data.flags & FLAG_VERTOFFSET) != 0);
    float3 offset = float3(0, applyOffset ? -y2 : 0.f, 0);
    
    float3 worldPos = data.position + (offset) + right * x + float3(0,1,0) * y;

    o_pos = mul(proj, mul(view, float4(worldPos, 1)));
    o_uv = flip ? float2(1.f - i_uv.x, i_uv.y) : i_uv;
    o_index = spriteIndex;
}

Texture2D g_palettes : register(t3);
Texture2D<uint> g_colormaps : register(t4);
Texture2D<float> g_fuzz : register(t5, space2);

float random(float2 n) {
    return frac(sin(dot(n, float2(12.9898, 78.233))) * 143758.5453);
}

float darkness(float2 c) {
    // Compute random offset based on seed and x coordinate
    float r = random(float2(g_obj.seed, c.x));
    // Sample fuzz lookup texture at y coordinate plus random offset modulo size
    float u = frac(c.y / 50.0 + r);

    return g_fuzz.Load(int3(u * 50.0, 0, 0));
}

void clip(float2 uv, uint index) {
    uint2 texSize;
    g_textures[NonUniformResourceIndex(index)].GetDimensions(texSize.x, texSize.y);
    uint2 pixel = uint2(uv * texSize);
    uint colormapValue = g_textures[NonUniformResourceIndex(index)].Load(int3(pixel, 0));
    bool transparent = (colormapValue & 0x100) == 0;
    if(transparent) discard;
}

void PSMain(
	in float4 i_pos : SV_Position,
	in float2 i_uv : TEXCOORD0,
    nointerpolation in uint i_index : TEXCOORD1,
	out float4 o_col : SV_Target0
) {
    clip(frac(i_uv), i_index);

    // Ensure fuzz coordinate is identical for each fragment in fuzz macro-pixel
    float2 c;

    uint2 texSize;
    g_textures[NonUniformResourceIndex(i_index)].GetDimensions(texSize.x, texSize.y);

    // Use window coordinates if ratio is non-zero
    if (g_obj.ratio != 0.0)
        // Invert y coordinate since GL convention is opposite Doom's
        c = floor(float2(i_pos.x / g_obj.ratio, -i_pos.y / g_obj.ratio));
    else
        // Use texture coordinates
        c = floor(i_uv * texSize);

    // [XA] new for 0.25: use darkness as an alpha value so the game can
    // pass in a non-black gl_color for pain/gamma support in indexed lightmode
    o_col = float4(0.f, 0.f, 0.f, darkness(c));
}
)";

static std::string s_skyShaderCode = Shaders::getCodeHeader() + R"(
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
    uint extraLight;
    uint colormapOverride;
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

struct TextureInfo {
    uint2 size;
};
StructuredBuffer<TextureInfo> g_textureInfo : register(t5);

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

    if(g_obj.kind == 3) { // skyWall
        o_textureIndex = i_sideAndTextureIdx.y == 3 ? secData.floorPic : secData.ceilingPic;
    }
    else if(g_obj.kind == 4) { // skyFloor
        float delta = secData.floorHeight - secData.baseFloorHeight;
        pos.y += delta;
        o_textureIndex = secData.floorPic;
    }
    else { // skyCeiling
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
    if(g_obj.kind != 3) o_pos.z = 0;
}

Texture2D g_palettes : register(t3);
Texture2D<uint> g_colormaps : register(t4);
Texture2D<uint> g_textures[] : register(t0, space1);

uint indexColor(float2 uv, uint index, uint2 texSize) {
    uint2 pixel = uint2(uv * texSize);
    uint colormapValue = g_textures[NonUniformResourceIndex(index)].Load(int3(pixel, 0));
    bool transparent = (colormapValue & 0x100) == 0;
    if(transparent) discard;
    return colormapValue & 0xFF;
}

float4 indexRGB(uint colorIndex, uint li) {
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

    float tilesPerTurn = max(1.0, round(5.0 * DOOM_SKY_WIDTH / float(texSize.x)));
    float skyScaleX = tilesPerTurn / 5.0;
    float skyScaleY = DOOM_SKY_HEIGHT / float(texSize.y);

    float skyOffsetY = 1.0 - skyScaleY;

    float camRot = atan2(-cameraRight.z, cameraRight.x);
    float halfFov = atan(1.0 / proj[0][0]);
    float screenRot = -uv.x * halfFov;
    uv.x = (screenRot - camRot) * (2.0 / PI);

    float screenAspect = proj[0][0] / proj[1][1];
    float verticalScale = screenAspect * (DOOM_SKY_WIDTH / DOOM_SKY_HEIGHT) * halfFov * (2.0 / PI);
    uv.y = (uv.y + 1.0) * verticalScale + r.y;

    // other gl based ports also apparently do this
    // to match software scale
    uv /= 0.8;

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
    uint2 texSize = g_textureInfo[NonUniformResourceIndex(i_textureIndex)].size;
    float2 uvs = calculateUVs(i_p, i_r, texSize);
    uint colormapIndex = indexColor(frac(uvs), i_textureIndex, texSize);
    o_col = indexRGB(colormapIndex, colormapOverride);
}
)";

static std::string s_pspriteShaderCode = Shaders::getCodeHeader() + R"(
#pragma pack_matrix(column_major)
#define DOOMLIGHTFACTOR 200.0

cbuffer SceneConstants : register(b0) {
    float4x4 view;
    float4x4 proj;
    float3 position;
    float3 right;
    uint palette;
    uint extraLight;
    uint colormapOverride;
};

struct ObjectConstants {
    float4 position;
    uint texture;
    uint sector;
    float ratio;
    float seed;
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

    o_pos = float4(pos, 1, 1);
    o_uv = i_uv;
    o_lightLevel = lightLevel / 256.f;
}

Texture2D g_palettes : register(t2);
Texture2D<uint> g_colormaps : register(t3);
Texture2D<float> g_fuzz : register(t4);

float indexLight(float z, float lightlevel) {
    float L = floor(63.0 * lightlevel + 0.5);
    float min_L = clamp(36.0 - L, 0.0, 31.0);
    return clamp(59.0 + DOOMLIGHTFACTOR - L - DOOMLIGHTFACTOR / max(0.0, z), min_L, 31.0);
}

uint indexColor(float2 uv, uint index, uint2 texSize) {
    uint2 pixel = uint2(uv * texSize);
    uint colormapValue = g_textures[NonUniformResourceIndex(index)].Load(int3(pixel, 0));
    bool transparent = (colormapValue & 0x100) == 0;
    if(transparent) discard;
    return colormapValue & 0xFF;
}

float4 indexRGB(uint colorIndex, uint li) {
    uint paletteIndex = g_colormaps.Load(int3(colorIndex, li, 0));
    return g_palettes.Load(int3(paletteIndex, palette, 0));
}

float linearizeDepth(float z, float nearZ, float farZ) {
    return 1.0 / (1.0 + 99.0 * z);
}

float random(float2 n) {
    return frac(sin(dot(n, float2(12.9898, 78.233))) * 143758.5453);
}

float darkness(float2 c) {
    // Compute random offset based on seed and x coordinate
    float r = random(float2(g_obj.seed, c.x));
    // Sample fuzz lookup texture at y coordinate plus random offset modulo size
    float u = frac(c.y / 50.0 + r);

    return g_fuzz.Load(int3(u * 50.0, 0, 0));
}

void clip(float2 uv, uint index, uint2 texSize) {
    uint2 pixel = uint2(uv * texSize);
    uint colormapValue = g_textures[NonUniformResourceIndex(index)].Load(int3(pixel, 0));
    bool transparent = (colormapValue & 0x100) == 0;
    if(transparent) discard;
}

void PSMain(
	in float4 i_pos : SV_Position,
	in float2 i_uv : TEXCOORD0,
    nointerpolation in float i_lightLevel : TEXCOORD1,
	out float4 o_col : SV_Target0
) {
    uint2 texSize;
    g_textures[NonUniformResourceIndex(g_obj.texture)].GetDimensions(texSize.x, texSize.y);

    if(g_obj.seed == -2.f) {
        float2 uvs = i_uv;
        uint li = colormapOverride;
        if(li == 0) {
            float light = indexLight(linearizeDepth(i_pos.z, 0.01f, 1.f), i_lightLevel);
            li = uint(clamp(floor(light + 0.5), 0.0, 31.0));
        }
        uint colormapIndex = indexColor(frac(uvs), g_obj.texture, texSize);
        o_col = indexRGB(colormapIndex, li);
        return;
    }

    clip(frac(i_uv), g_obj.texture, texSize);

    // Ensure fuzz coordinate is identical for each fragment in fuzz macro-pixel
    float2 c;

    // Use window coordinates if ratio is non-zero
    if (g_obj.ratio != 0.0)
        // Invert y coordinate since GL convention is opposite Doom's
        c = floor(float2(i_pos.x / g_obj.ratio, -i_pos.y / g_obj.ratio));
    else
        // Use texture coordinates
        c = floor(i_uv * texSize);

    // [XA] new for 0.25: use darkness as an alpha value so the game can
    // pass in a non-black gl_color for pain/gamma support in indexed lightmode
    o_col = float4(0.f, 0.f, 0.f, darkness(c));
}
)";

static std::string s_tranShaderCode = Shaders::getCodeHeader() + R"(
#pragma pack_matrix(column_major)
#define DOOMLIGHTFACTOR 200.0

cbuffer SceneConstants : register(b0) {
    float4x4 view;
    float4x4 proj;
    float3 position;
    float3 right;
    uint palette;
    uint extraLight;
    uint colormapOverride;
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

struct TextureInfo {
    uint2 size;
};
StructuredBuffer<TextureInfo> g_textureInfo : register(t4);

Texture2D<uint> g_textures[] : register(t0, space1);

void VSMain(
	float3 i_pos : POSITION,
    float2 i_uv : TEXCOORD0,
    uint i_sectorIdx : TEXCOORD1,
    uint2 i_sideAndTextureIdx : TEXCOORD2,
	out float4 o_pos : SV_Position,
	out float2 o_uv : TEXCOORD0,
    nointerpolation out float o_lightLevel : TEXCOORD1,
    nointerpolation out uint o_textureIndex : TEXCOORD2,
    nointerpolation out uint o_slot : TEXCOORD3
) {
    SectorData secData = g_sectorBuf[i_sectorIdx];

    float3 pos = i_pos;
    float2 uvs = i_uv;

    uint lightLevel = secData.floorLightLevel;
    uint textureIndex = 0;

    SideData sideData = g_sideBuf[i_sideAndTextureIdx.x];
    if(i_sideAndTextureIdx.y == 0) textureIndex = sideData.topTexture;
    else if(i_sideAndTextureIdx.y != 3) textureIndex = sideData.middleTexture;
    else textureIndex = sideData.bottomTexture;
    uvs.x += sideData.xOffset;
    if(i_sideAndTextureIdx.y != 2) uvs.y += sideData.yOffset;

    lightLevel += extraLight;

    uvs /= g_textureInfo[NonUniformResourceIndex(textureIndex)].size;

    o_pos = mul(proj, mul(view, float4(pos, 1)));
    o_uv = uvs;
    o_lightLevel = lightLevel / 256.f;
    o_textureIndex = textureIndex;
    o_slot = i_sideAndTextureIdx.y;
}

Texture2D g_palettes : register(t2);
Texture2D<uint> g_colormaps : register(t3);

float indexLight(float z, float lightlevel) {
    float L = floor(63.0 * lightlevel + 0.5);
    float min_L = clamp(36.0 - L, 0.0, 31.0);
    return clamp(59.0 + DOOMLIGHTFACTOR - L - DOOMLIGHTFACTOR / max(0.0, z), min_L, 31.0);
}

uint indexColor(float2 uv, uint index, bool isMid) {
    uint2 pixel = uint2(uv * g_textureInfo[NonUniformResourceIndex(index)].size);
    uint colormapValue = g_textures[NonUniformResourceIndex(index)].Load(int3(pixel, 0));
    bool transparent = (colormapValue & 0x100) == 0;
    if(transparent && isMid) discard;
    return colormapValue & 0xFF;
}

float4 indexRGB(uint colorIndex, uint li) {
    uint paletteIndex = g_colormaps.Load(int3(colorIndex, li, 0));
    return g_palettes.Load(int3(paletteIndex, palette, 0));
}

float linearizeDepth(float z, float nearZ, float farZ) {
    return 1.0 / (1.0 + 99.0 * z);
}

void PSMain(
	in float4 i_pos : SV_Position,
	in float2 i_uv : TEXCOORD0,
    nointerpolation in float i_lightLevel : TEXCOORD1,
    nointerpolation in uint i_textureIndex : TEXCOORD2,
    nointerpolation in uint i_slot : TEXCOORD3,
	out float4 o_accum : SV_Target0,
	out float4 o_reveal : SV_Target1
) {
    float2 uvs = i_uv;
    uint li = colormapOverride;
    if(li == 0) {
        float light = indexLight(linearizeDepth(i_pos.z, 0.01f, 1.f), i_lightLevel);
        li = uint(clamp(floor(light + 0.5), 0.0, 31.0));
    }
    uint colormapIndex = indexColor(frac(uvs), i_textureIndex, i_slot == 2);
    float4 color = indexRGB(colormapIndex, li);

    const float alpha = 0.66f;

    o_accum = float4(color.rgb * alpha, alpha);
    o_reveal = float4(0.0, 0.0, 0.0, alpha);
}
)";

std::shared_ptr<Shader> Shaders::getBaseVertexShader() {
    return App::get()->getAssetManager()->getShaderFromCode(
        s_baseShaderCode, "VSMain", ShaderType::Vertex, ShaderLanguage::HLSL, "BaseVS");
}

std::shared_ptr<Shader> Shaders::getBasePixelShader() {
    return App::get()->getAssetManager()->getShaderFromCode(
        s_baseShaderCode, "PSMain", ShaderType::Pixel, ShaderLanguage::HLSL, "BasePS");
}

std::shared_ptr<Shader> Shaders::getInstanceVertexShader() {
    return App::get()->getAssetManager()->getShaderFromCode(
        s_instanceShaderCode, "VSMain", ShaderType::Vertex, ShaderLanguage::HLSL, "InstanceVS");
}

std::shared_ptr<Shader> Shaders::getInstancePixelShader() {
    return App::get()->getAssetManager()->getShaderFromCode(
        s_instanceShaderCode, "PSMain", ShaderType::Pixel, ShaderLanguage::HLSL, "InstancePS");
}

std::shared_ptr<Shader> Shaders::getSkyVertexShader() {
    return App::get()->getAssetManager()->getShaderFromCode(
        s_skyShaderCode, "VSMain", ShaderType::Vertex, ShaderLanguage::HLSL, "SkyVS");
}

std::shared_ptr<Shader> Shaders::getSkyPixelShader() {
    return App::get()->getAssetManager()->getShaderFromCode(
        s_skyShaderCode, "PSMain", ShaderType::Pixel, ShaderLanguage::HLSL, "SkyPS");
}

std::shared_ptr<Shader> Shaders::getPspriteVertexShader() {
    return App::get()->getAssetManager()->getShaderFromCode(
        s_pspriteShaderCode, "VSMain", ShaderType::Vertex, ShaderLanguage::HLSL, "PSpriteVS");
}

std::shared_ptr<Shader> Shaders::getPspritePixelShader() {
    return App::get()->getAssetManager()->getShaderFromCode(
        s_pspriteShaderCode, "PSMain", ShaderType::Pixel, ShaderLanguage::HLSL, "PSpritePS");
}

std::shared_ptr<Shader> Shaders::getTranVertexShader() {
    return App::get()->getAssetManager()->getShaderFromCode(
        s_tranShaderCode, "VSMain", ShaderType::Vertex, ShaderLanguage::HLSL, "TranVS");
}

std::shared_ptr<Shader> Shaders::getTranPixelShader() {
    return App::get()->getAssetManager()->getShaderFromCode(
        s_tranShaderCode, "PSMain", ShaderType::Pixel, ShaderLanguage::HLSL, "TranPS");
}

std::shared_ptr<Shader> Shaders::getFuzzVertexShader() {
    return App::get()->getAssetManager()->getShaderFromCode(
        s_fuzzShaderCode, "VSMain", ShaderType::Vertex, ShaderLanguage::HLSL, "FuzzVS");
}

std::shared_ptr<Shader> Shaders::getFuzzPixelShader() {
    return App::get()->getAssetManager()->getShaderFromCode(
        s_fuzzShaderCode, "PSMain", ShaderType::Pixel, ShaderLanguage::HLSL, "FuzzPS");
}