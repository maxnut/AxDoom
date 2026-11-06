#pragma once

#include "engine/render/shader.hpp"

struct alignas(16) SceneConstants {
    glm::mat4x4 m_view;
    glm::mat4x4 m_projection;
    glm::vec3 m_position;
    char pad[4];
    glm::vec3 m_right;
    uint32_t m_palette = 0;
    uint32_t m_extraLight = 0;
    uint32_t m_colormapOverride = 0;
};

struct alignas(8) SectorData {
    uint32_t m_lightLevelFloor = 255;
    uint32_t m_lightLevelCeiling = 255;
    uint32_t m_floorPic = 0;
    uint32_t m_ceilingPic = 0;
    float m_baseFloorHeight = 0;
    float m_baseCeilingHeight = 0;
    float m_floorHeight = 0;
    float m_ceilingHeight = 0;
    glm::vec2 m_floorOffset;
    glm::vec2 m_ceilingOffset;
};

struct alignas(4) SidedefData {
    uint32_t m_topTexture = 0;
    uint32_t m_middleTexture = 0;
    uint32_t m_bottomTexture = 0;
    float m_xOffset = 0;
    float m_yOffset = 0;
};

struct alignas(4) TextureInfo {
    uint32_t m_width = 0;
    uint32_t m_height = 0;
};

struct alignas(16) InstanceData {
    enum Flags {
        Fullbright = 1 << 0,
        ApplyVerticalOffset = 1 << 1
    };

    void setFlag(uint32_t flag, bool active) {
        if (active)
            m_flags |= flag;
        else
            m_flags &= ~flag;
    }

    glm::vec3 m_position;
    uint32_t m_frameIndex = 0;
    uint32_t m_sectorIndex = 0;
    uint32_t m_angleInt = 0;
    uint32_t m_flags = 0;
};

struct GPUSpriteFrame {
    std::array<int32_t, 16> m_frames;
    uint32_t m_flip = 0;
    int32_t m_rotate = 0;
};

struct GPUSpriteData {
    uint32_t m_width = 0, m_height = 0, m_leftOffset = 0, m_topOffset = 0;
};

namespace Shaders {
const std::string& getCodeHeader();
std::shared_ptr<Shader> getBaseVertexShader();
std::shared_ptr<Shader> getBasePixelShader();
std::shared_ptr<Shader> getInstanceVertexShader();
std::shared_ptr<Shader> getInstancePixelShader();
std::shared_ptr<Shader> getFuzzVertexShader();
std::shared_ptr<Shader> getFuzzPixelShader();
std::shared_ptr<Shader> getSkyVertexShader();
std::shared_ptr<Shader> getSkyPixelShader();
std::shared_ptr<Shader> getPspriteVertexShader();
std::shared_ptr<Shader> getPspritePixelShader();
std::shared_ptr<Shader> getTranVertexShader();
std::shared_ptr<Shader> getTranPixelShader();
}