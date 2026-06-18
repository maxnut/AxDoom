#include "engine/render/vertex.hpp"

std::array<nvrhi::VertexAttributeDesc, 2> Vertex::attributes = {
    nvrhi::VertexAttributeDesc()
        .setName("POSITION")
        .setFormat(nvrhi::Format::RGB32_FLOAT)
        .setOffset(offsetof(Vertex, m_position))
        .setElementStride(sizeof(Vertex)),
    nvrhi::VertexAttributeDesc()
        .setName("TEXCOORD0")
        .setFormat(nvrhi::Format::RG32_FLOAT)
        .setOffset(offsetof(Vertex, m_texCoord))
        .setElementStride(sizeof(Vertex)),
};