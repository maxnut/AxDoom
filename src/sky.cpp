#include "sky.hpp"
#include "engine/core/app.hpp"
#include "nvrhi/nvrhi.h"
#include <memory>

namespace sky {

static glm::vec3 getCubeDirection(CubeFace face, float u, float v) {
    // u,v in [-1, 1]
    switch (face) {
    case POS_X:
        return {1.0f, -v, -u};
    case NEG_X:
        return {-1.0f, -v, u};
    case POS_Y:
        return {u, 1.0f, v};
    case NEG_Y:
        return {u, -1.0f, -v};
    case POS_Z:
        return {u, -v, 1.0f};
    case NEG_Z:
        return {-u, -v, -1.0f};
    }
    return {0, 0, 0};
}

static void directionToSkyUV(const glm::vec3& dir, const SkyTexture& sky, float& outU, float& outV) {
    // horizontal angle
    float u = std::atan2(dir.z, dir.x); // [-pi, pi]
    u = (u / (2.0f * 3.14159265f)) + 0.5f;

    // vertical mapping (simple approximation)
    float v = 0.5f - dir.y * 0.5f;

    outU = u;
    outV = v;
}

static std::vector<uint16_t> buildFace(const SkyTexture& sky, CubeFace face, size_t width, size_t height) {
    std::vector<uint16_t> pixels;
    pixels.resize(width * height);

    for (size_t y = 0; y < height; y++) {
        for (size_t x = 0; x < width; x++) {
            float u = (2.0f * (x + 0.5f) / width) - 1.0f;
            float v = (2.0f * (y + 0.5f) / height) - 1.0f;

            glm::vec3 dir = glm::normalize(getCubeDirection(face, u, v));

            float su, sv;
            directionToSkyUV(dir, sky, su, sv);

            int sx = (int)(su * sky.m_width);
            int sy = (int)(sv * sky.m_height);

            uint16_t c = sky.sample(sx, sy);
            pixels[y * width + x] = c;
        }
    }

    return pixels;
}

uint16_t SkyTexture::sample(size_t x, size_t y) const {
    return m_indices[y * m_width + x];
}

std::shared_ptr<Texture> getSkyCubemap(std::vector<uint16_t> sky, size_t width, size_t height) {
    std::array<std::shared_ptr<Texture>, 6> cubemapFaces;
    SkyTexture skyTexture{width, height, sky};
    for (size_t i = 0; i < 6; i++) {
        auto indices = buildFace(skyTexture, (CubeFace)i, width, height);
        cubemapFaces[i] = App::get()->getAssetManager()->getTexture(
            (uint8_t*)indices.data(), width, height, nvrhi::Format::R16_UINT, 2);
    }

    nvrhi::IDevice* device = App::get()->getDeviceManager()->getDevice();

    nvrhi::TextureDesc cubeDesc;
    cubeDesc.dimension = nvrhi::TextureDimension::TextureCube;
    cubeDesc.width = width;
    cubeDesc.height = height;
    cubeDesc.format = nvrhi::Format::R16_UINT; // example
    cubeDesc.arraySize = 6;
    cubeDesc.mipLevels = 1;
    cubeDesc.isShaderResource = true;
    cubeDesc.enableAutomaticStateTracking(nvrhi::ResourceStates::ShaderResource);
    cubeDesc.debugName = "SkyCubemap";

    nvrhi::TextureHandle cubeTex = device->createTexture(cubeDesc);

    nvrhi::ICommandList* cmd = App::get()->getDeviceManager()->getCommandList();

    nvrhi::TextureSlice srcSlice{};
    srcSlice.arraySlice = 0;
    srcSlice.mipLevel = 0;

    for (size_t i = 0; i < 6; i++) {
        nvrhi::TextureSlice dstSlice{};
        srcSlice.arraySlice = i;
        srcSlice.mipLevel = 0;

        cmd->copyTexture(cubeTex, dstSlice, cubemapFaces[i]->getHandle(), srcSlice);
    }

    return std::make_shared<Texture>(cubeTex, width, height, 6);
}

}