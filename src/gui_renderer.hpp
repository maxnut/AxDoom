#pragma once

#include "engine/render/buffer.hpp"
#include "engine/render/mesh.hpp"
#include "engine/render/shader.hpp"
#include "font.hpp"
#include "nvrhi/nvrhi.h"
#include "shaders.hpp"
#include "stretch.hpp"
#include "wad_manager.hpp"

#include <string_view>

class GUIRenderer {
public:
    struct InstanceData {
        uint32_t index;
        uint32_t palette;
        uint32_t cmap;
        float x1, x2, y1, y2;
        float uRepeat = 1, vRepeat = 1;
    };

    GUIRenderer();

    void drawTexture(float x, float y, const std::string& name, bool center, int cm, doom::PatchTranslation flags);
    void drawTexture(float x, float y, const LumpTexture& texture, bool center, int cm, doom::PatchTranslation flags);
    void drawString(int cx, int cy, int color, std::string_view string, Font& font);
    void drawStringCentered(int cx, int cy, int color, std::string_view string, Font& font);
    void writeText(int x, int y, std::string_view string, int cm, Font& font);
    void drawTabs(const char** pages, int page, int m, int y, Font& font);
    void fillTexture(float x, float y, const std::string& name, float width, float height, doom::PatchTranslation flags);
    void fillTexture(float x, float y, const LumpTexture& texture, float width, float height, doom::PatchTranslation flags);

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