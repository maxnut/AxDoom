#pragma once

#include "engine/world/aabb.hpp"
#include "vertex.hpp"
#include <cfloat>

class MeshBase {
public:
    void build(void* vertexData, size_t vertexByteSize, void* indexData, size_t indexByteSize);
    void updateVertices(void* vertexData, size_t vertexByteSize);

    nvrhi::BufferHandle getVertexBuffer() const { return m_vertexBuffer; }
    nvrhi::BufferHandle getIndexBuffer() const { return m_indexBuffer; }
    const AABB& getAABB() const { return m_aabb; }

protected:
    nvrhi::BufferHandle m_vertexBuffer;
    nvrhi::BufferHandle m_indexBuffer;
    AABB m_aabb;
};

template<typename VertexT = Vertex>
class MeshTemplate : public MeshBase {
public:
    MeshTemplate() : MeshBase() {}

    void addVertex(const VertexT& vertex) { m_vertices.push_back(vertex); }
    void addIndex(uint32_t index) { m_indices.push_back(index); }

    void setVertices(const std::vector<VertexT>& vertices) { m_vertices = vertices; }
    void setIndices(const std::vector<uint32_t>& indices) { m_indices = indices; }

    std::vector<VertexT>& getVertices() { return m_vertices; }
    std::vector<uint32_t>& getIndices() { return m_indices; }

    void build(bool keepData) {
        assert(!m_vertices.empty() && !m_indices.empty());
        MeshBase::build(m_vertices.data(), m_vertices.size() * sizeof(VertexT), m_indices.data(), m_indices.size() * sizeof(uint32_t));
        calculateAABB();
        if(keepData) return;
        m_vertices.clear();
        m_indices.clear();
    }
    void updateVertices() {
        assert(m_vertexBuffer);
        assert(!m_vertices.empty());
        MeshBase::updateVertices(m_vertices.data(), m_vertices.size() * sizeof(VertexT));
        calculateAABB();
    }

    void calculateAABB() {
        glm::vec3 min = {FLT_MAX, FLT_MAX, FLT_MAX};
        glm::vec3 max = {-FLT_MAX, -FLT_MAX, -FLT_MAX};

        for(const auto& v : m_vertices) {
            if(v.m_position.x < min.x) min.x = v.m_position.x;
            if(v.m_position.x > max.x) max.x = v.m_position.x;

            if(v.m_position.y < min.y) min.y = v.m_position.y;
            if(v.m_position.y > max.y) max.y = v.m_position.y;

            if(v.m_position.z < min.z) min.z = v.m_position.z;
            if(v.m_position.z > max.z) max.z = v.m_position.z;
        }

        if(min.x == 0) min.x = -1;
        if(min.y == 0) min.y = -1;
        if(min.z == 0) min.z = -1;
        if(max.x == 0) max.x = 1;
        if(max.y == 0) max.y = 1;
        if(max.z == 0) max.z = 1;

        m_aabb.m_max = max;
        m_aabb.m_min = min;
    }

protected:
    std::vector<VertexT> m_vertices;
    std::vector<uint32_t> m_indices;
};

using Mesh = MeshTemplate<Vertex>;