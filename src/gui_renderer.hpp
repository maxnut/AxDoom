#pragma once

#include "engine/render/buffer.hpp"
#include "engine/render/mesh.hpp"
#include "engine/render/shader.hpp"
#include "engine/render/stretch.hpp"
#include "wm_types.hpp"

class GUIRenderer {
public:
    struct alignas(16) InstanceData {
        uint32_t index;
        uint32_t palette;
        uint32_t cmap;
        float x1, x2, y1, y2;
        float uRepeat = 1, vRepeat = 1;
        uint32_t textureIsColorIndex = 0;
        char pad1[8];
        glm::vec4 color{0.f};
    };

    GUIRenderer();

    void drawTexture(float x, float y, const std::string& name, bool center, PatchTranslation flags, glm::vec4 tint = glm::vec4{0.f});
    void drawTexture(float x, float y, const LumpTexture& texture, bool center, PatchTranslation flags, glm::vec4 tint = glm::vec4{0.f});
    void fillTexture(float x, float y, const std::string& name, float width, float height, PatchTranslation flags);
    void fillFlat(float x, float y, const std::string& name, float width, float height, PatchTranslation flags);
    void fillTexture(float x, float y, const LumpTexture& texture, float width, float height, PatchTranslation flags);
    void fillBlock(int x, int y, int width, int height, int col);
    void fillRect(float x, float y, float width, float height, int col, PatchTranslation flags, float alpha = 1.0f);
    void clearBorder();

    void draw();

private:
    nvrhi::GraphicsPipelineHandle m_gPipeline = nullptr;
    nvrhi::BindingSetHandle m_set = nullptr;
    std::shared_ptr<Shader> m_vs = nullptr;
    std::shared_ptr<Shader> m_ps = nullptr;
    std::shared_ptr<Mesh> m_mesh = nullptr;
    std::vector<InstanceData> m_draws;
    Buffer m_instanceBuffer;
};