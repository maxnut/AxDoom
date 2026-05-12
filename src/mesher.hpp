#pragma once

#include "engine/render/material.hpp"
#include "engine/render/mesh.hpp"
#include "glm/ext/vector_float4.hpp"
#include "wad/wad.hpp"
#include <algorithm>
#include <earcut/earcut.hpp>

namespace mapbox {
namespace util {

template <>
struct nth<0, Vertex> {
    inline static auto get(const Vertex &t) {
        return t.m_position.x;
    };
};
template <>
struct nth<1, Vertex> {
    inline static auto get(const Vertex &t) {
        return t.m_position.z;
    };
};

} // namespace util
} // namespace mapbox

struct ShapeNew {
    bool operator==(const ShapeNew& other) const {
        auto copy = m_vertices;
        std::sort(copy.begin(), copy.end());
        auto copy2 = other.m_vertices;
        std::sort(copy2.begin(), copy2.end());
        return copy == copy2;
    }
    
    bool sharesAnyVertices(const ShapeNew& other) {
        for(uint16_t first : m_vertices) {
            for(uint16_t second : other.m_vertices) {
                if(first == second) return true;
            }
        }
        return false;
    }

    bool contains(const ShapeNew& other, const wad::Map& map) const;
    bool containsPoint(const glm::vec2& point, const wad::Map& map) const;

    float aabbLeft() const { return m_aabb.x; }
    float aabbRight() const { return m_aabb.z; }
    float aabbBottom() const { return m_aabb.y; }
    float aabbTop() const { return m_aabb.w; }
    
    // TODO probably not always correct, but hopefully good enough
    float size() const { return (aabbRight() - aabbLeft()) * (aabbTop() - aabbBottom()); }

    std::vector<Vertex> getVertices(const wad::Map& map) const;

    std::vector<uint16_t> m_vertices;
    glm::vec4 m_aabb{0.f};
    bool m_useless = false;
};

template<> struct std::hash<ShapeNew> {
    std::size_t operator()(ShapeNew const& s) const noexcept {
        size_t seed = 0;
        auto copy = s.m_vertices;
        std::sort(copy.begin(), copy.end());
        for(uint16_t vertex : copy) {
            nvrhi::hash_combine(seed, vertex);
        }
        return seed;
    }
};

struct ShapeNewTreeNode {
    const ShapeNew* m_shape = nullptr;
    ShapeNewTreeNode* m_parent = nullptr;
    std::vector<std::shared_ptr<ShapeNewTreeNode>> m_children;
};

struct WallResult {
    std::shared_ptr<Mesh> m_mesh = nullptr;
    std::shared_ptr<Material> m_material = nullptr;
};

struct GroundResult {
    std::shared_ptr<Mesh> m_mesh = nullptr;
    std::shared_ptr<Material> m_material = nullptr;
    int m_height;
    bool m_ceiling;
};

struct GraphNode {
    uint16_t m_vertex;
    const wad::Linedef* m_linedef;
};

class Mesher {
public:
    using Graph = std::unordered_map<uint16_t, std::vector<GraphNode>>;

    enum WallType {
        MIDDLE,
        UPPER,
        LOWER,
        MIDDLE_FLOATING
    };
    
    Mesher(const wad::Map& map);
    std::vector<WallResult> generateWalls();
    std::vector<GroundResult> generateGroundNew();
    std::vector<ShapeNew> detectShapesNew(int sectorIdx);

private:
    std::vector<WallResult> wallsFromLinedef(const wad::Linedef& linedef);

    WallResult wallFromHeight(float floorHeight, float ceilingHeight, const wad::Vertex& start, const wad::Vertex& end, glm::vec2 texRes,
            glm::vec2 texOff, bool unpegged, WallType type);
    
    void assignMaterial(WallResult& res, std::shared_ptr<Texture> tex);
    void assignMaterial(GroundResult& res, std::shared_ptr<Texture> tex);

    std::pair<GroundResult, GroundResult> makeGroundResult(std::shared_ptr<Mesh> meshFloor, int sectorIdx);
    std::vector<WallResult> optimizeWalls(std::vector<WallResult> meshes);
    std::vector<GroundResult> optimizeGround(std::vector<GroundResult> results);

    Graph buildGraph(int sectorIdx);
    std::vector<std::shared_ptr<ShapeNewTreeNode>> buildTrees(std::vector<ShapeNew>& shapes);
    void determineUselessShapes(std::vector<ShapeNew>& shapes, Graph& graph, int sectorIdx);
    void buildShapesWithHoles(std::shared_ptr<ShapeNewTreeNode>& tree, std::vector<std::pair<const ShapeNew*, std::vector<const ShapeNew*>>>& res);
    std::shared_ptr<Mesh> triangulateShapeNew(const ShapeNew* shape, const std::vector<const ShapeNew*>& holes);
    
    std::vector<const wad::Linedef*> getSectorLinedefsExcludeInner(int sectorIdx);
    bool isLinedefInSectorExcludeInner(const wad::Linedef& linedef, int sectorIdx);

private:
    const wad::Map& m_map;
    std::unordered_map<Texture*, std::shared_ptr<Material>> m_cachedMaterials; 
    
    std::shared_ptr<Shader> m_vs = nullptr, m_ps = nullptr;
};