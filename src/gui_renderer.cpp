#include "gui_renderer.hpp"
#include "app.hpp"
#include "engine/render/vertex.hpp"
#include "wad_manager.hpp"

static std::string s_shader = R"(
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

struct InstanceData {
    uint texture;
    uint palette;
    uint cmap;
    float x1;
    float x2;
    float y1;
    float y2;
    float uR;
    float vR;
    uint textureIsColorIndex;
};

StructuredBuffer<InstanceData> g_buf : register(t3);

void VSMain(
    uint vertexID : SV_VertexID,
    uint instanceID : SV_InstanceID,
	float3 i_pos : POSITION,
    float2 i_uv : TEXCOORD0,
	out float4 o_pos : SV_Position,
	out float2 o_uv : TEXCOORD0,
    nointerpolation out uint o_index : TEXCOORD1
) {
    InstanceData obj = g_buf[instanceID];

    float2 pos;
    float2 uv;
    switch(vertexID)
    {
        case 0:
            pos = float2(obj.x1, obj.y2);
            uv = float2(i_uv.x, obj.vR);
            break;

        case 1:
            pos = float2(obj.x2, obj.y2);
            uv = float2(obj.uR, obj.vR);
            break;

        case 2:
            pos = float2(obj.x2, obj.y1);
            uv = float2(obj.uR, i_uv.y);
            break;

        default:
            pos = float2(obj.x1, obj.y1);
            uv = i_uv;
            break;
    }
    o_pos = float4(pos, 0, 1);
    o_uv = uv;
    o_index = instanceID;
}

Texture2D<uint> g_textures[] : register(t0, space1);
Texture2D g_palettes : register(t1);
Texture2D<uint> g_colormaps : register(t2);

uint indexColor(float2 uv, uint index) {
    uint2 texSize;
    g_textures[NonUniformResourceIndex(index)].GetDimensions(texSize.x, texSize.y);
    uint2 pixel = uint2(uv * texSize);
    uint colormapValue = g_textures[NonUniformResourceIndex(index)].Load(int3(pixel, 0));
    bool transparent = (colormapValue & 0x100) == 0;
    if(transparent) discard;
    return colormapValue & 0xFF;
}

float4 indexRGB(uint colorIndex, uint cmap, uint palette) {
    uint paletteIndex = g_colormaps.Load(int3(colorIndex, cmap, 0));
    return g_palettes.Load(int3(paletteIndex, palette, 0));
}

void PSMain(
	in float4 i_pos : SV_Position,
	in float2 i_uv : TEXCOORD0,
    nointerpolation in uint i_index : TEXCOORD1,
	out float4 o_col : SV_Target0
) {
    InstanceData obj = g_buf[i_index];
    float2 uvs = i_uv;
    uint colormapIndex = obj.textureIsColorIndex ? obj.texture : indexColor(frac(uvs), obj.texture);
    o_col = indexRGB(colormapIndex, obj.cmap, obj.palette);
}
)";

static uint32_t gcd(uint32_t n, uint32_t d) {
    return (d ? gcd(d, n % d) : n);
}

static void reduceFraction(uint32_t& num1, uint32_t& num2) {
    uint32_t g = gcd(num1, num2);
    num1 /= g;
    num2 /= g;
}

GUIRenderer::GUIRenderer() {
    DeviceManager* deviceManager = App::get()->getDeviceManager();
    AssetManager* assetManager = App::get()->getAssetManager();

    m_vs = assetManager->getShaderFromCode(s_shader, "VSMain", ShaderType::Vertex, ShaderLanguage::HLSL);
    m_ps = assetManager->getShaderFromCode(s_shader, "PSMain", ShaderType::Pixel, ShaderLanguage::HLSL);

    m_instanceBuffer = App::get()->getDeviceManager()->getStructuredBuffer(sizeof(InstanceData), 1 << 15);

    nvrhi::BindingLayoutDesc layoutDesc;
    layoutDesc.setVisibility(nvrhi::ShaderType::All);
    layoutDesc.addItem(nvrhi::BindingLayoutItem::StructuredBuffer_SRV(3))
        .addItem(nvrhi::BindingLayoutItem::Texture_SRV(1))
        .addItem(nvrhi::BindingLayoutItem::Texture_SRV(2));
    auto layout = deviceManager->getDevice()->createBindingLayout(layoutDesc);

    auto setDesc =
        nvrhi::BindingSetDesc()
            .addItem(nvrhi::BindingSetItem::StructuredBuffer_SRV(3, m_instanceBuffer.getHandle()))
            .addItem(nvrhi::BindingSetItem::Texture_SRV(1, WadManager::get()->getPalettesTexture()->getHandle()))
            .addItem(nvrhi::BindingSetItem::Texture_SRV(2, WadManager::get()->getColormapTexture()->getHandle()));
    m_set = deviceManager->getDevice()->createBindingSet(setDesc, layout);

    nvrhi::InputLayoutHandle inputLayout = deviceManager->getDevice()->createInputLayout(
        Vertex::attributes.data(), uint32_t(Vertex::attributes.size()), m_vs->getHandle());

    nvrhi::GraphicsPipelineDesc desc;
    desc.setPrimType(nvrhi::PrimitiveType::TriangleList);
    desc.renderState.depthStencilState.disableDepthWrite();
    desc.renderState.depthStencilState.disableDepthTest();
    desc.renderState.rasterState.cullMode = nvrhi::RasterCullMode::Back;
    desc.addBindingLayout(layout);
    desc.addBindingLayout(WadManager::get()->getTextureTable()->getLayout());
    desc.setInputLayout(inputLayout).setVertexShader(m_vs->getHandle()).setPixelShader(m_ps->getHandle());

    m_gPipeline = deviceManager->getDevice()->createGraphicsPipeline(
        desc, App::get()->getRenderer()->getFramebuffer()->getFramebufferInfo());

    m_mesh = std::make_shared<Mesh>();
    std::array<Vertex, 4> vertices{Vertex{{-1.0f, -1.0f, 0.0f}, {0.0f, 1.0f}},
                                   {{1.0f, -1.0f, 0.0f}, {1.0f, 1.0f}},
                                   {{1.0f, 1.0f, 0.0f}, {1.0f, 0.0f}},
                                   {{-1.0f, 1.0f, 0.0f}, {0.0f, 0.0f}}};
    std::array<uint32_t, 6> indices{2, 1, 0, 3, 2, 0};
    m_mesh->getVertices().insert(m_mesh->getVertices().begin(), vertices.begin(), vertices.end());
    m_mesh->getIndices().insert(m_mesh->getIndices().begin(), indices.begin(), indices.end());
    m_mesh->build(false);
}

void GUIRenderer::drawTexture(float x, float y, const std::string& name, bool center, int cm, PatchTranslation flags) {
    drawTexture(x, y, WadManager::get()->getTexture(name, true), center, cm, flags);
}

void GUIRenderer::drawTexture(
    float x, float y, const LumpTexture& texture, bool center, int cm, PatchTranslation flags) {
    float width, height;
    float xpos, ypos;
    int cmap;
    int leftoffset, topoffset;

    cmap = ((flags & VPT_TRANS) ? cm : 0);

    if (!texture.m_patch) return;
    if (flags & VPT_NOOFFSET) {
        leftoffset = 0;
        topoffset = 0;
    } else {
        leftoffset = texture.m_patch->m_leftOffset;
        topoffset = texture.m_patch->m_topOffset;
    }

    // [FG] automatically center wide patches without horizontal offset
    if (center) {
        if (texture.m_patch->m_width > 320 && leftoffset == 0) x -= (float)(texture.m_patch->m_width - 320) / 2;
    }

    auto r = App::get()->getRenderer();
    auto fbi = r->getFramebuffer()->getFramebufferInfo();

    if (flags & VPT_STRETCH_MASK) {
        StretchParam* params = r->getStretch().getParams(flags);

        xpos = (float)((x - leftoffset) * params->video->width) / 320.0f + params->deltax1;
        ypos = (float)((y - topoffset) * params->video->height) / 200.0f + params->deltay1;
        width = (float)(texture.m_texture->getWidth() * params->video->width) / 320.0f;
        height = (float)(texture.m_texture->getHeight() * params->video->height) / 200.0f;

        // if (TOP_ALIGNMENT(flags & VPT_STRETCH_MASK))
        //     ypos += global_patch_top_offset;
    } else {
        xpos = (float)(x - leftoffset);
        ypos = (float)(y - topoffset);
        width = (float)(texture.m_texture->getWidth());
        height = (float)(texture.m_texture->getHeight());
    }

    auto toNdcX = [&](float x) { return (x / fbi.width) * 2.0f - 1.0f; };
    auto toNdcY = [&](float y) { return 1.0f - (y / fbi.height) * 2.0f; };

    InstanceData data{texture.m_textureTableIndex,
                      0,
                      (uint32_t)cmap,
                      toNdcX(xpos),
                      toNdcX(xpos + width),
                      toNdcY(ypos),
                      toNdcY(ypos + height)};
    m_draws.push_back(data);
}

void GUIRenderer::fillTexture(
    float x, float y, const std::string& name, float width, float height, PatchTranslation flags) {
    fillTexture(x, y, WadManager::get()->getTexture(name), width, height, flags);
}

void GUIRenderer::fillTexture(
    float x, float y, const LumpTexture& texture, float width, float height, PatchTranslation flags) {
    float fU2, fV2;

    if (!texture.m_texture) return;
    Texture* t = texture.m_texture.get();

    auto r = App::get()->getRenderer();
    auto& fbi = r->getFramebuffer()->getFramebufferInfo();

    // [XA] ...this flag means "stretch". welp.
    if (flags & VPT_STRETCH_REAL) {
        fU2 = 1.0f;
        fV2 = 1.0f;
    } else if (flags & VPT_STRETCH) {
        StretchParam* params = r->getStretch().getParams(flags);

        fU2 = (float)width / (float)t->getWidth() / (params->video->width / 320.f);
        fV2 = (float)height / (float)t->getHeight() / (params->video->height / 200.f);
    } else {
        fU2 = (float)width / (float)t->getWidth();
        fV2 = (float)height / (float)t->getHeight();
    }

    auto toNdcX = [&](float x) { return (x / fbi.width) * 2.0f - 1.0f; };
    auto toNdcY = [&](float y) { return 1.0f - (y / fbi.height) * 2.0f; };

    InstanceData data{texture.m_textureTableIndex,
                      0,
                      (uint32_t)0,
                      toNdcX(x),
                      toNdcX(x + width),
                      toNdcY(y),
                      toNdcY(y + height),
                      fU2,
                      fV2};
    m_draws.push_back(data);
}

void GUIRenderer::fillBlock(int x, int y, int width, int height, int col) {
    auto fb = App::get()->getRenderer()->getFramebuffer();
    auto& fbi = fb->getFramebufferInfo();
    auto toNdcX = [&](float x) { return (x / fbi.width) * 2.0f - 1.0f; };
    auto toNdcY = [&](float y) { return 1.0f - (y / fbi.height) * 2.0f; };

    InstanceData data{
        (uint32_t)col, 0, (uint32_t)0, toNdcX(x), toNdcX(x + width), toNdcY(y), toNdcY(y + height), 1, 1, true};
    m_draws.push_back(data);
}

void GUIRenderer::clearBorder() {
    int bordtop, bordbottom, bordleft, bordright;

    auto r = App::get()->getRenderer();
    auto& fbi = r->getFramebuffer()->getFramebufferInfo();
    auto& stretch = r->getStretch();

    if (stretch.render_stretch_hud == patch_stretch_fit_to_width) return;

    bordleft = stretch.wide_offsetx;
    bordright = stretch.wide_offset2x - stretch.wide_offsetx;
    bordtop = stretch.wide_offsety;
    bordbottom = stretch.wide_offset2y - stretch.wide_offsety;

    if (bordtop > 0) {
        
        fillBlock(0, 0, fbi.width, bordtop, 0);
        
        fillBlock(0, fbi.height - bordbottom, fbi.width, bordbottom, 0);
    }

    if (bordleft > 0) {
        
        fillBlock(0, bordtop, bordleft, fbi.height - bordbottom - bordtop, 0);
        
        fillBlock(fbi.width - bordright, bordtop, bordright, fbi.height - bordbottom - bordtop, 0);
    }
}

void GUIRenderer::draw() {
    if (m_draws.empty()) return;

    nvrhi::ICommandList* cmd = App::get()->getDeviceManager()->getCommandList();

    m_instanceBuffer.write(cmd, m_draws.data(), sizeof(InstanceData) * m_draws.size());

    auto fb = App::get()->getRenderer()->getFramebuffer();
    auto fbi = fb->getFramebufferInfo();

    nvrhi::GraphicsState state;
    state.pipeline = m_gPipeline;
    state.bindings = {m_set, WadManager::get()->getTextureTable()};

    state.viewport.addViewportAndScissorRect(fb->getFramebufferInfo().getViewport());
    state.framebuffer = fb;
    state.vertexBuffers = {{m_mesh->getVertexBuffer(), 0, 0}};
    state.indexBuffer = {m_mesh->getIndexBuffer(), nvrhi::Format::R32_UINT, 0};
    cmd->setGraphicsState(state);

    nvrhi::DrawArguments args;
    args.setVertexCount(6);
    args.setInstanceCount(m_draws.size());
    cmd->drawIndexed(args);

    m_draws.clear();
}