#pragma once

#include "engine/render/buffer.hpp"
#include "device_manager.hpp"
#include "engine/render/shader.hpp"
#include "engine/render/texture.hpp"
#include "shader-compiler/shader_compiler.hpp"
#include "shader-compiler/spirv_reflector.hpp"

struct ShaderKey {
    std::string code;
    std::string entrypoint;
    ShaderType type;
    ShaderLanguage language;

    bool operator==(const ShaderKey&) const = default;
};

struct ShaderCodeKeyHash {
    size_t operator()(const ShaderKey& key) const {
        size_t seed = std::hash<std::string>{}(key.code);

        auto combine = [&seed](size_t hash) { seed ^= hash + 0x9e3779b9 + (seed << 6) + (seed >> 2); };

        combine(std::hash<std::string>{}(key.entrypoint));
        combine(std::hash<ShaderType>{}(key.type));
        combine(std::hash<ShaderLanguage>{}(key.language));

        return seed;
    }
};

class AssetManager {
public:
    AssetManager(DeviceManager* deviceManager)
        : m_deviceManager(deviceManager) {}

    std::shared_ptr<Shader> getShaderFromBytecode(std::span<uint8_t> bytecode,
                                                  const std::string& entrypoint,
                                                  nvrhi::ShaderType shaderType,
                                                  const std::string& debugName = "",
                                                  ShaderLanguage language = ShaderLanguage::Count);
    std::shared_ptr<Shader> getShaderFromBytecode(const std::filesystem::path& file,
                                                  const std::string& entrypoint,
                                                  nvrhi::ShaderType shaderType,
                                                  const std::string& debugName = "",
                                                  ShaderLanguage language = ShaderLanguage::Count);
    std::shared_ptr<Shader> getShaderFromCode(const std::string& code,
                                              const std::string& entrypoint,
                                              ShaderType type,
                                              ShaderLanguage language,
                                              const std::string& debugName = "");
    std::shared_ptr<Shader> getShader(const std::filesystem::path& file,
                                      const std::string& entrypoint,
                                      ShaderType type,
                                      ShaderLanguage language);

    std::shared_ptr<Texture> getTexture(uint8_t* data,
                                        uint32_t width,
                                        uint32_t height,
                                        nvrhi::Format format = nvrhi::Format::RGBA8_UNORM,
                                        size_t arraySize = 1,
                                        const std::string& debugName = "");
    std::shared_ptr<Texture> getTexture(std::span<uint8_t> data,
                                        uint32_t width,
                                        uint32_t height,
                                        nvrhi::Format format = nvrhi::Format::RGBA8_UNORM,
                                        size_t arraySize = 1,
                                        const std::string& debugName = "") {
        return getTexture(data.data(), width, height, format, arraySize, debugName);
    }
    std::shared_ptr<Texture> getTexture(const std::filesystem::path& file);

private:
    nvrhi::ShaderType toNvrhiShaderType(ShaderType type);
    ShaderType toShaderType(nvrhi::ShaderType type);

private:
    DeviceManager* m_deviceManager;
    ShaderCompiler compiler;
    SPIRVReflector m_reflector;
    ankerl::unordered_dense::map<ShaderKey, std::shared_ptr<Shader>, ShaderCodeKeyHash> m_shaderCache;
};