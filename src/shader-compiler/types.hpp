#pragma once

#include "spirv-reflect/spirv_reflect.h"

#include <filesystem>
#include <string>
#include <vector>

enum class ShaderType {
    Vertex = 0,
    Pixel = 1,
    Compute = 2,
    Count
};

enum class ShaderLanguage {
    GLSL = 0,
    HLSL = 1,
    Count
};

struct MacroDefine {
    std::string name;
    std::string value;
};

struct ShaderCompileDesc {
    std::string source;
    std::string entryPoint = "main";

    ShaderType stage;
    ShaderLanguage language;

    std::vector<std::filesystem::path> includeDirs = {"."};
    std::vector<MacroDefine> defines;

    bool optimize = true;
    bool debugInfo = false;
};

enum class DescriptorType {
    UniformBuffer,
    StorageBuffer,
    Sampler,
    CombinedImageSampler,
    SampledImage,
    StorageImage
};

struct DescriptorBinding {
    uint32_t set;
    uint32_t binding;
    DescriptorType type;
    uint32_t count;

    std::string name;
};

struct ShaderReflection {
    ~ShaderReflection() { spvReflectDestroyShaderModule(&m_module); }
    SpvReflectShaderModule m_module;
};

struct ShaderCompileResult {
    std::vector<uint8_t> spirv;

    std::string errors;
    bool success = false;
};