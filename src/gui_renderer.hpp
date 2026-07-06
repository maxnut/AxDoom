#pragma once

#include "engine/render/mesh.hpp"
#include "engine/render/shader.hpp"
#include "font.hpp"
#include "nvrhi/nvrhi.h"
#include "stretch.hpp"
#include "wad_manager.hpp"

#include <string_view>

class GUIRenderer {
public:
    GUIRenderer();

    void drawTexture(float x, float y, const std::string& name, bool center, int cm, doom::PatchTranslation flags);
    void drawTexture(float x, float y, const LumpTexture& texture, bool center, int cm, doom::PatchTranslation flags);
    void drawString(int cx, int cy, int color, std::string_view string, Font& font);
    void drawStringCentered(int cx, int cy, int color, std::string_view string, Font& font);
    void writeText(int x, int y, std::string_view string, int cm, Font& font);
    void drawTabs(const char** pages, int page, int m, int y, Font& font);

private:
    nvrhi::GraphicsPipelineHandle m_gPipeline = nullptr;
    nvrhi::BindingSetHandle m_set = nullptr;
    std::shared_ptr<Shader> m_vs = nullptr;
    std::shared_ptr<Shader> m_ps = nullptr;
    std::shared_ptr<Mesh> m_mesh = nullptr;
};