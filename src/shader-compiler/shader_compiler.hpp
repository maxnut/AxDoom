#pragma once

#include "shader-compiler/types.hpp"

class ShaderCompiler {
public:
    ShaderCompileResult compile(const ShaderCompileDesc& desc);
};