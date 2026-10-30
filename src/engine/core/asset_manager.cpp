#include "engine/core/asset_manager.hpp"
#include "nvrhi/nvrhi.h"
#include <filesystem>
#include <iterator>
#define STB_IMAGE_IMPLEMENTATION
#include "stb/stb_image.h"

static std::stringstream readEntireFile(const std::filesystem::path& path) {
    std::ifstream t(path);
    std::stringstream buffer;
    buffer << t.rdbuf();
    return buffer;
}

std::shared_ptr<Shader> AssetManager::getShaderFromBytecode(std::span<uint8_t> bytecode,
                                                            const std::string& entrypoint,
                                                            nvrhi::ShaderType shaderType,
                                                            const std::string& debugName,
                                                            ShaderLanguage language) {
    nvrhi::ShaderDesc desc;
    desc.setShaderType(shaderType);
    desc.setDebugName(debugName);
    desc.setEntryName(entrypoint);
    auto handle = m_deviceManager->getDevice()->createShader(desc, bytecode.data(), bytecode.size());
    std::shared_ptr<Shader> shader = std::shared_ptr<Shader>(
        new Shader(handle, entrypoint, toShaderType(shaderType), m_reflector.reflect(bytecode), language));
    return shader;
}

std::shared_ptr<Shader> AssetManager::getShaderFromBytecode(const std::filesystem::path& file,
                                                            const std::string& entrypoint,
                                                            nvrhi::ShaderType shaderType,
                                                            const std::string& debugName,
                                                            ShaderLanguage language) {
    std::ifstream input(file, std::ios::binary);
    std::vector<uint8_t> buffer(std::istreambuf_iterator<char>(input), {});
    auto shader =
        getShaderFromBytecode(buffer, entrypoint, shaderType, debugName.empty() ? file.filename().string() : debugName);
    return shader;
}

std::shared_ptr<Shader> AssetManager::getShaderFromCode(const std::string& code,
                                                        const std::string& entrypoint,
                                                        ShaderType type,
                                                        ShaderLanguage language,
                                                        const std::string& debugName) {
    ShaderKey key{code, entrypoint, type, language};
    if (auto it = m_shaderCache.find(key); it != m_shaderCache.end()) return it->second;

    ShaderCompileResult vsRes = compiler.compile({code, entrypoint, type, language, {"."}, {}, true, true});
    if (!vsRes.errors.empty()) {
        std::cerr << vsRes.errors << std::endl;
        return nullptr;
    }

    auto shader = getShaderFromBytecode(vsRes.spirv, entrypoint, toNvrhiShaderType(type), debugName, language);
    if (shader) m_shaderCache.emplace(std::move(key), shader);
    return shader;
}

std::shared_ptr<Shader> AssetManager::getShader(const std::filesystem::path& file,
                                                const std::string& entrypoint,
                                                ShaderType type,
                                                ShaderLanguage language) {
    ShaderKey key{std::filesystem::absolute(file).string(), entrypoint, type, language};
    if (auto it = m_shaderCache.find(key); it != m_shaderCache.end()) return it->second;

    ShaderCompileResult vsRes = compiler.compile({readEntireFile(file).str(), entrypoint, type, language});
    if (!vsRes.errors.empty()) {
        std::cerr << vsRes.errors << std::endl;
        return nullptr;
    }

    auto shader = getShaderFromBytecode(vsRes.spirv, entrypoint, toNvrhiShaderType(type));
    if (shader) m_shaderCache.emplace(std::move(key), shader);
    return shader;
}

std::shared_ptr<Texture> AssetManager::getTexture(uint8_t* data,
                                                  uint32_t textureWidth,
                                                  uint32_t textureHeight,
                                                  nvrhi::Format format,
                                                  size_t arraySize,
                                                  const std::string& debugName) {
    auto textureDesc = nvrhi::TextureDesc()
                           .setDimension(nvrhi::TextureDimension::Texture2D)
                           .setWidth(textureWidth)
                           .setHeight(textureHeight)
                           .setArraySize(arraySize)
                           .setFormat(format)
                           .enableAutomaticStateTracking(nvrhi::ResourceStates::ShaderResource)
                           .setDebugName(debugName);

    nvrhi::TextureHandle handle = m_deviceManager->getDevice()->createTexture(textureDesc);

    size_t textureRowPitch = textureHeight == 1 ? 0 : textureWidth * nvrhi::getFormatInfo(format).bytesPerBlock;
    auto cmd = m_deviceManager->getCommandList();
    cmd->writeTexture(handle, 0, 0, data, textureRowPitch);
    std::shared_ptr<Texture> texture = std::shared_ptr<Texture>(new Texture(handle, textureWidth, textureHeight));
    return texture;
}

std::shared_ptr<Texture> AssetManager::getTexture(const std::filesystem::path& file) {
    int textureWidth = 0, textureHeight = 0;
    stbi_uc* pixels = stbi_load(file.string().c_str(), &textureWidth, &textureHeight, nullptr, STBI_rgb_alpha);

    std::shared_ptr<Texture> texture = nullptr;

    if (pixels) {
        texture =
            getTexture(pixels, textureWidth, textureHeight, nvrhi::Format::RGBA8_UNORM, 1, file.filename().string());
    } else {
        const char* errorMessage = stbi_failure_reason();
        throw std::runtime_error(std::string(errorMessage) + " (" + file.string() + ")");
    }

    stbi_image_free(pixels);
    return texture;
}

nvrhi::ShaderType AssetManager::toNvrhiShaderType(ShaderType type) {
    switch (type) {
    case ShaderType::Vertex:
        return nvrhi::ShaderType::Vertex;
    case ShaderType::Pixel:
        return nvrhi::ShaderType::Pixel;
    case ShaderType::Compute:
        return nvrhi::ShaderType::Compute;
    case ShaderType::Count:
        break;
    }
    return nvrhi::ShaderType::None;
}

ShaderType AssetManager::toShaderType(nvrhi::ShaderType type) {
    switch (type) {
    case nvrhi::ShaderType::Vertex:
        return ShaderType::Vertex;
    case nvrhi::ShaderType::Pixel:
        return ShaderType::Pixel;
    case nvrhi::ShaderType::Compute:
        return ShaderType::Compute;
    default:
        break;
    }
    return ShaderType::Count;
}