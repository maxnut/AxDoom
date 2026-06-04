#pragma once

#include "engine/render/material.hpp"
#include "engine/render/mesh.hpp"
#include "engine/render/texture.hpp"
#include "glm/ext/vector_float4.hpp"
#include "wad/wad.hpp"
#include <algorithm>
#include <earcut/earcut.hpp>
#include <memory>
#include <unordered_map>
#include <unordered_set>

namespace mapbox {
namespace util {

template <> struct nth<0, Vertex> {
    inline static auto get(const Vertex& t) { return t.m_position.x; };
};
template <> struct nth<1, Vertex> {
    inline static auto get(const Vertex& t) { return t.m_position.z; };
};

} // namespace util
} // namespace mapbox

struct Shape {
    enum class Kind { Shape, Hole, Useless };

    bool operator==(const Shape& other) const {
        if (std::abs(m_area) != std::abs(other.m_area))
            return false;
        if (m_aabb != other.m_aabb)
            return false;

        auto copy = m_vertices;
        std::sort(copy.begin(), copy.end());
        auto copy2 = other.m_vertices;
        std::sort(copy2.begin(), copy2.end());
        return copy == copy2;
    }

    bool sharesAnyVertices(const Shape& other) {
        for (uint16_t first : m_vertices) {
            for (uint16_t second : other.m_vertices) {
                if (first == second)
                    return true;
            }
        }
        return false;
    }

    bool contains(const Shape& other, const wad::Map& map) const;
    bool containsPoint(const glm::vec2& point, const wad::Map& map) const;

    float aabbLeft() const { return m_aabb.x; }
    float aabbRight() const { return m_aabb.z; }
    float aabbBottom() const { return m_aabb.y; }
    float aabbTop() const { return m_aabb.w; }

    std::vector<Vertex> getVertices(const wad::Map& map) const;

    std::vector<uint16_t> m_vertices;
    glm::vec4 m_aabb{0.f};
    Kind m_kind = Kind::Shape;
    float m_area = 0.f;
};

template <> struct std::hash<Shape> {
    std::size_t operator()(Shape const& s) const noexcept {
        size_t seed = 0;
        auto copy = s.m_vertices;
        std::sort(copy.begin(), copy.end());
        for (uint16_t vertex : copy) {
            nvrhi::hash_combine(seed, vertex);
        }
        return seed;
    }
};

struct ShapeNewTreeNode {
    const Shape* m_shape = nullptr;
    ShapeNewTreeNode* m_parent = nullptr;
    std::vector<std::shared_ptr<ShapeNewTreeNode>> m_children;
};

enum WallType { MIDDLE, UPPER, LOWER, MIDDLE_FLOATING };

class WallResult {
public:
    WallResult() = default;
    WallResult(std::shared_ptr<Mesh> mesh)
        : m_mesh(mesh) {}
    WallResult(std::shared_ptr<Mesh> mesh, std::shared_ptr<Material> material)
        : m_mesh(mesh)
        , m_material(material) {}

    std::shared_ptr<Mesh> m_mesh = nullptr;
    std::shared_ptr<Material> m_material = nullptr;

private:
    int64_t m_frontSector = -1;
    int64_t m_backSector = -1;
    WallType m_wallType;

    friend class Mesher;
};

struct GroundResult {
    std::shared_ptr<Mesh> m_mesh = nullptr;
    std::shared_ptr<Material> m_material = nullptr;
    int64_t m_sector = -1;
    int m_height;
    bool m_ceiling;
};

struct HalfEdge {
    uint16_t m_from, m_to;
    size_t m_twin = -1, m_next = -1;
    float m_angle;
    const wad::Linedef* m_linedef = nullptr;
    bool m_visited = false;
};

struct Graph {
    std::vector<HalfEdge> m_list;
    std::unordered_map<uint16_t, std::vector<size_t>> m_mapping;
};

struct SplitPrepare {
    struct Entry {
        uint64_t m_idx = 0;
        uint8_t m_mode = 0;
    };
    std::unordered_map<std::shared_ptr<Mesh>, std::vector<Entry>> m_affected;
};

struct OptimizedWalls {
    std::vector<WallResult> m_walls;
    std::unordered_map<int64_t, std::pair<SplitPrepare, SplitPrepare>> m_splits;
};

class Mesher {
public:
    Mesher(const wad::Map& map);
    OptimizedWalls generateWalls();
    std::vector<GroundResult> generateGroundNew();
    std::vector<Shape> detectShapesNew(int sectorIdx);

private:
    std::vector<WallResult> wallsFromLinedef(const wad::Linedef& linedef);

    WallResult wallFromHeight(float floorHeight,
                              float ceilingHeight,
                              const wad::Vertex& start,
                              const wad::Vertex& end,
                              glm::vec2 texRes,
                              glm::vec2 texOff,
                              bool unpegged,
                              WallType type);

    void assignMaterial(WallResult& res, std::shared_ptr<Texture> tex);
    void assignMaterial(GroundResult& res, std::shared_ptr<Texture> tex);

    std::pair<GroundResult, GroundResult> makeGroundResult(std::shared_ptr<Mesh> meshFloor, int sectorIdx);
    OptimizedWalls optimizeWalls(std::vector<WallResult> meshes);
    std::vector<GroundResult> optimizeGround(std::vector<GroundResult> results);

    Graph buildGraph(int sectorIdx);
    std::vector<std::shared_ptr<ShapeNewTreeNode>> buildTrees(std::vector<Shape>& shapes);
    void determineUselessShapes(std::vector<Shape>& shapes, Graph& graph, int sectorIdx);
    void buildShapesWithHoles(std::shared_ptr<ShapeNewTreeNode>& tree,
                              std::vector<std::pair<const Shape*, std::vector<const Shape*>>>& res);
    std::shared_ptr<Mesh> triangulateShapeNew(const Shape* shape, const std::vector<const Shape*>& holes);

    std::vector<const wad::Linedef*> getSectorLinedefsExcludeInner(int sectorIdx);
    bool isLinedefInSectorExcludeInner(const wad::Linedef& linedef, int sectorIdx);

private:
    const wad::Map& m_map;
    std::unordered_map<Texture*, std::shared_ptr<Material>> m_cachedMaterials;
    std::unordered_set<int64_t> m_movingSectors;

    std::shared_ptr<Shader> m_vs = nullptr, m_ps = nullptr;
};