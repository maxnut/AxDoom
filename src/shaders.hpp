#pragma once

#include "engine/render/shader.hpp"

#include <memory>

namespace Shaders {
    std::shared_ptr<Shader> getBaseVertexShader();
    std::shared_ptr<Shader> getBasePixelShader();
    std::shared_ptr<Shader> getInstanceVertexShader();
    std::shared_ptr<Shader> getInstancePixelShader();
}