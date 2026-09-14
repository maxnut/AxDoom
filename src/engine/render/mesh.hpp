#pragma once

#include "vertex.hpp"
#include <cfloat>

class MeshBase {
public:
    void build(void* vertexData, size_t vertexByteSize, void* indexData, size_t indexByteSize);
    void updateVertices(void* vertexData, size_t vertexByteSize);

    nvrhi::BufferHandle getVertexBuffer() const { return m_vertexBuffer; }
    nvrhi::BufferHandle getIndexBuffer() const { return m_indexBuffer; }

protected:
    nvrhi::BufferHandle m_vertexBuffer;
    nvrhi::BufferHandle m_indexBuffer;
};

template <typename VertexT = Vertex> class MeshTemplate : public MeshBase {
public:
    MeshTemplate()
        : MeshBase() {}

    void addVertex(const VertexT& vertex) { m_vertices.push_back(vertex); }
    void addIndex(uint32_t index) { m_indices.push_back(index); }

    void setVertices(const std::vector<VertexT>& vertices) { m_vertices = vertices; }
    void setIndices(const std::vector<uint32_t>& indices) { m_indices = indices; }

    std::vector<VertexT>& getVertices() { return m_vertices; }
    std::vector<uint32_t>& getIndices() { return m_indices; }

    void build(bool keepData) {
        MeshBase::build(m_vertices.data(),
                        m_vertices.size() * sizeof(VertexT),
                        m_indices.data(),
                        m_indices.size() * sizeof(uint32_t));
        if (keepData) return;
        m_vertices.clear();
        m_indices.clear();
    }
    void updateVertices() {
        assert(m_vertexBuffer);
        assert(!m_vertices.empty());
        MeshBase::updateVertices(m_vertices.data(), m_vertices.size() * sizeof(VertexT));
    }

protected:
    std::vector<VertexT> m_vertices;
    std::vector<uint32_t> m_indices;
};

using Mesh = MeshTemplate<Vertex>;