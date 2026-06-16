#include "doom_vertex.hpp"

std::array<nvrhi::VertexAttributeDesc, 4> DoomVertex::attributes = {
    nvrhi::VertexAttributeDesc()
        .setName("POSITION")
        .setFormat(nvrhi::Format::RGB32_FLOAT)
        .setOffset(offsetof(DoomVertex, m_position))
        .setElementStride(sizeof(DoomVertex)),
    nvrhi::VertexAttributeDesc()
        .setName("TEXCOORD0")
        .setFormat(nvrhi::Format::RG32_FLOAT)
        .setOffset(offsetof(DoomVertex, m_texCoord))
        .setElementStride(sizeof(DoomVertex)),
    nvrhi::VertexAttributeDesc()
        .setName("TEXCOORD1")
        .setFormat(nvrhi::Format::R32_UINT)
        .setOffset(offsetof(DoomVertex, m_sectorIndex))
        .setElementStride(sizeof(DoomVertex)),
    nvrhi::VertexAttributeDesc()
        .setName("TEXCOORD2")
        .setFormat(nvrhi::Format::RG32_UINT)
        .setOffset(offsetof(DoomVertex, m_sideAndTexIndex))
        .setElementStride(sizeof(DoomVertex)),
};