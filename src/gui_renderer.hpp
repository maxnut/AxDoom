#pragma once

#include "engine/render/mesh.hpp"
#include "engine/render/shader.hpp"
#include "nvrhi/nvrhi.h"
#include "stretch.hpp"
#include "wad_manager.hpp"

class GUIRenderer {
public:
    GUIRenderer();

    void drawTexture(float x, float y, const std::string& name, bool center, int cm, doom::PatchTranslation flags);
    void drawTexture(float x, float y, const LumpTexture& texture, bool center, int cm, doom::PatchTranslation flags);

private:
    nvrhi::GraphicsPipelineHandle m_gPipeline = nullptr;
    nvrhi::BindingSetHandle m_set = nullptr;
    std::shared_ptr<Shader> m_vs = nullptr;
    std::shared_ptr<Shader> m_ps = nullptr;
    std::shared_ptr<Mesh> m_mesh = nullptr;
};