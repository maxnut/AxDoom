#pragma once

#include "shader-compiler/types.hpp"

#include "nvrhi/nvrhi.h"

class Shader {
public:
    nvrhi::ShaderHandle getHandle() const { return m_handle; }
    const ShaderReflection& getReflectionData() const { return *m_reflection; }

private:
    Shader(nvrhi::ShaderHandle handle, const std::string& entrypoint, ShaderType type, std::shared_ptr<ShaderReflection> reflection, ShaderLanguage language = ShaderLanguage::Count)
        : m_handle(handle), m_entrypoint(entrypoint), m_type(type), m_reflection(reflection), m_language(language) {}

private:
    nvrhi::ShaderHandle m_handle = nullptr;
    ShaderType m_type = ShaderType::Count;
    ShaderLanguage m_language = ShaderLanguage::Count;
    std::shared_ptr<ShaderReflection> m_reflection = nullptr;
    std::string m_entrypoint = "";

friend class AssetManager;
};