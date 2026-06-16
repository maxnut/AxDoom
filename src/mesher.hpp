#pragma once

#include "ankerl/unordered_dense.h"
#include "doom/map.hpp"
#include "doom_vertex.hpp"
#include "engine/render/material.hpp"
#include "engine/render/texture.hpp"
#include "glm/ext/vector_float4.hpp"
#include "split.hpp"

#include <algorithm>
#include <earcut/earcut.hpp>
#include <memory>

namespace mapbox {
namespace util {

template <> struct nth<0, DoomVertex> {
    inline static auto get(const DoomVertex& t) { return t.m_position.x; };
};
template <> struct nth<1, DoomVertex> {
    inline static auto get(const DoomVertex& t) { return t.m_position.z; };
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

    bool contains(const Shape& other, const doom::Map& map) const;
    bool containsPoint(const glm::vec2& point, const doom::Map& map) const;

    float aabbLeft() const { return m_aabb.x; }
    float aabbRight() const { return m_aabb.z; }
    float aabbBottom() const { return m_aabb.y; }
    float aabbTop() const { return m_aabb.w; }

    std::vector<DoomVertex> getVertices(const doom::Map& map) const;

    std::vector<uint32_t> m_vertices;
    glm::vec4 m_aabb{0.f};
    Kind m_kind = Kind::Shape;
    float m_area = 0.f;
    uint32_t m_sectorIdx = 0;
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

struct ShapeTreeNode {
    const Shape* m_shape = nullptr;
    ShapeTreeNode* m_parent = nullptr;
    std::vector<std::shared_ptr<ShapeTreeNode>> m_children;
};

class WallResult {
public:
    WallResult() = default;
    WallResult(std::shared_ptr<DoomMesh> mesh)
        : m_mesh(mesh) {}
    WallResult(std::shared_ptr<DoomMesh> mesh, std::shared_ptr<Material> material)
        : m_mesh(mesh)
        , m_material(material) {}

    std::shared_ptr<DoomMesh> m_mesh = nullptr;
    std::shared_ptr<Material> m_material = nullptr;

private:
    WallType m_wallType;
    float m_texResY = 0;
    float m_texOffY = 0;
    const doom::Fixed* m_floorHeight = nullptr;
    const doom::Fixed* m_ceilingHeight = nullptr;
    bool m_unpegged = false;
    bool m_inverted = false;
    int64_t m_floorSector = -1;
    int64_t m_ceilingSector = -1;

    friend class Mesher;
};

struct GroundResult {
    std::shared_ptr<DoomMesh> m_mesh = nullptr;
    std::shared_ptr<Material> m_material = nullptr;
    int m_height;
    bool m_ceiling;
};

struct HalfEdge {
    uint32_t m_from, m_to;
    size_t m_twin = -1, m_next = -1;
    float m_angle;
    const doom::Linedef* m_linedef = nullptr;
    bool m_visited = false;
};

struct Graph {
    std::vector<HalfEdge> m_list;
    ankerl::unordered_dense::map<uint32_t, std::vector<size_t>> m_mapping;
};

struct OptimizedWalls {
    std::vector<WallResult> m_walls;
    ankerl::unordered_dense::map<int64_t, Split> m_splits;
};

class Mesher {
public:
    Mesher(const doom::Map& map, Buffer sectorBuffer);
    OptimizedWalls generateWalls();
    std::vector<GroundResult> generateGround();
    std::vector<Shape> detectShapes(int sectorIdx);

private:
    std::vector<WallResult> wallsFromLinedef(const doom::Linedef& linedef);

    WallResult wallFromHeight(float floorHeight,
                              float ceilingHeight,
                              const doom::Vertex* start,
                              const doom::Vertex* end,
                              glm::vec2 texRes,
                              glm::vec2 texOff,
                              bool unpegged,
                              WallType type,
                              uint32_t sectorIdx,
                              uint32_t sidedefIndex);

    void assignMaterial(WallResult& res, std::shared_ptr<Texture> tex, bool sky);
    void assignMaterial(GroundResult& res, std::shared_ptr<Texture> tex, bool sky);

    std::pair<GroundResult, GroundResult> makeGroundResult(std::shared_ptr<DoomMesh> meshFloor, uint32_t sectorIdx);
    OptimizedWalls optimizeWalls(std::vector<WallResult> meshes);
    std::vector<GroundResult> optimizeGround(std::vector<GroundResult> results);

    Graph buildGraph(uint32_t sectorIdx);
    std::vector<std::shared_ptr<ShapeTreeNode>> buildTrees(std::vector<Shape>& shapes);
    void determineUselessShapes(std::vector<Shape>& shapes, Graph& graph, uint32_t sectorIdx);
    void buildShapesWithHoles(std::shared_ptr<ShapeTreeNode>& tree,
                              std::vector<std::pair<const Shape*, std::vector<const Shape*>>>& res);
    std::shared_ptr<DoomMesh> triangulateShape(const Shape* shape, const std::vector<const Shape*>& holes);

    std::vector<const doom::Linedef*> getSectorLinedefsExcludeInner(uint32_t sectorIdx);
    bool isLinedefInSectorExcludeInner(const doom::Linedef& linedef, uint32_t sectorIdx);
    std::shared_ptr<Texture> tryGetSkyLine(const doom::Sector* sec, const std::string& fallback);

private:
    const doom::Map& m_map;
    ankerl::unordered_dense::map<Texture*, std::shared_ptr<Material>> m_cachedMaterials;
    ankerl::unordered_dense::map<std::string, std::shared_ptr<Texture>> m_cachedSkyboxes;
    ankerl::unordered_dense::set<uint32_t> m_movingSectors;
    Buffer m_sectorBuffer;

    std::shared_ptr<Shader> m_vs = nullptr, m_ps = nullptr;
    std::shared_ptr<Shader> m_skyVs = nullptr, m_skyPs = nullptr;
};