#include "utils.hpp"
#include "ankerl/unordered_dense.h"
#include "doom/map.hpp"
#include "doom/specials.hpp"
#include "engine/core/app.hpp"

static ankerl::unordered_dense::map<std::string, std::string> s_skyFlatToTexture{
    {"F_SKY1", "SKY1"},
    {"F_SKY2", "SKY2"},
    {"F_SKY3", "SKY3"},
};

LumpTexture utils::tryGetSkyLine(const doom::Map& map, const doom::Sector* sec, const std::string& fallback) {
    const doom::Linedef* skyline = nullptr;
    if (sec->floorsky & doom::PL_SKYFLAT_LINE) {
        skyline = &map.m_linedefs[sec->floorsky & ~doom::PL_SKYFLAT_LINE];
    } else if (sec->ceilingsky & doom::PL_SKYFLAT_LINE) {
        skyline = &map.m_linedefs[sec->ceilingsky & ~doom::PL_SKYFLAT_LINE];
    }
    return skyline ? map.m_sidedefs[skyline->sidenum[0]].toptexture
                   : WadManager::get()->getTexture(s_skyFlatToTexture[fallback]);
}

LumpTexture utils::tryGetFloorSkyLine(const doom::Map& map, const doom::Sector* sec, const std::string& fallback) {
    const doom::Linedef* skyline = nullptr;
    if (sec->floorsky & doom::PL_SKYFLAT_LINE) {
        skyline = &map.m_linedefs[sec->floorsky & ~doom::PL_SKYFLAT_LINE];
    }
    return skyline ? map.m_sidedefs[skyline->sidenum[0]].toptexture
                   : WadManager::get()->getTexture(s_skyFlatToTexture[fallback]);
}

LumpTexture utils::tryGetCeilingSkyLine(const doom::Map& map, const doom::Sector* sec, const std::string& fallback) {
    const doom::Linedef* skyline = nullptr;
    if (sec->ceilingsky & doom::PL_SKYFLAT_LINE) {
        skyline = &map.m_linedefs[sec->ceilingsky & ~doom::PL_SKYFLAT_LINE];
    }
    return skyline ? map.m_sidedefs[skyline->sidenum[0]].toptexture
                   : WadManager::get()->getTexture(s_skyFlatToTexture[fallback]);
}

bool utils::isSky(const std::string& name) {
    return s_skyFlatToTexture.contains(name);
}

void utils::drawFullScreenQuad(nvrhi::ICommandList* cmd, nvrhi::GraphicsState& state) {
    auto deviceManager = App::get()->getDeviceManager();
    static nvrhi::BufferHandle vertexBuffer = nullptr, indexBuffer = nullptr;
    if (!vertexBuffer) {
        std::array<Vertex, 4> vertices{Vertex{{-1.0f, -1.0f, 0.0f}, {0.0f, 1.0f}},
                                       {{1.0f, -1.0f, 0.0f}, {1.0f, 1.0f}},
                                       {{1.0f, 1.0f, 0.0f}, {1.0f, 0.0f}},
                                       {{-1.0f, 1.0f, 0.0f}, {0.0f, 0.0f}}};
        std::array<uint32_t, 6> indices{2, 1, 0, 3, 2, 0};

        nvrhi::BufferDesc vertexBufferDesc;
        vertexBufferDesc.byteSize = vertices.size() * sizeof(Vertex);
        vertexBufferDesc.isVertexBuffer = true;
        vertexBufferDesc.debugName = "VertexBuffer";
        vertexBufferDesc.initialState = nvrhi::ResourceStates::CopyDest;
        vertexBuffer = deviceManager->getDevice()->createBuffer(vertexBufferDesc);

        cmd->beginTrackingBufferState(vertexBuffer, nvrhi::ResourceStates::CopyDest);
        cmd->writeBuffer(vertexBuffer, vertices.data(), vertices.size() * sizeof(Vertex));
        cmd->setPermanentBufferState(vertexBuffer, nvrhi::ResourceStates::VertexBuffer);

        nvrhi::BufferDesc indexBufferDesc;
        indexBufferDesc.byteSize = indices.size() * sizeof(uint32_t);
        indexBufferDesc.isIndexBuffer = true;
        indexBufferDesc.debugName = "IndexBuffer";
        indexBufferDesc.initialState = nvrhi::ResourceStates::CopyDest;
        indexBuffer = deviceManager->getDevice()->createBuffer(indexBufferDesc);

        cmd->beginTrackingBufferState(indexBuffer, nvrhi::ResourceStates::CopyDest);
        cmd->writeBuffer(indexBuffer, indices.data(), indices.size() * sizeof(uint32_t));
        cmd->setPermanentBufferState(indexBuffer, nvrhi::ResourceStates::IndexBuffer);
    }

    state.vertexBuffers = {{vertexBuffer, 0, 0}};
    state.indexBuffer = {indexBuffer, nvrhi::Format::R32_UINT, 0};
    cmd->setGraphicsState(state);
    nvrhi::DrawArguments args;
    args.setVertexCount(6);
    cmd->drawIndexed(args);
}

int utils::icompare(std::string_view a, std::string_view b) {
    auto tolower = [](unsigned char c) { return std::tolower(c); };

    auto mismatch = std::mismatch(
        a.begin(), a.end(), b.begin(), b.end(), [&](char ac, char bc) { return tolower(ac) == tolower(bc); });

    if (mismatch.first != a.end() && mismatch.second != b.end()) {
        auto ca = tolower(*mismatch.first);
        auto cb = tolower(*mismatch.second);
        return (ca < cb) ? -1 : 1;
    }

    if (a.size() < b.size())
        return -1;
    if (a.size() > b.size())
        return 1;
    return 0;
}