#pragma once

#include "engine/render/material.hpp"
#include "engine/render/mesh.hpp"
#include "glm/ext/vector_float4.hpp"
#include "wad/wad.hpp"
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

struct Shape {
    std::vector<wad::Linedef> m_linedefs;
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

class Mesher {
public:
    enum WallType {
        MIDDLE,
        UPPER,
        LOWER,
        MIDDLE_FLOATING
    };
    
    Mesher(const wad::Map& map);
    std::vector<WallResult> generateWalls();
    std::vector<GroundResult> generateGround();
    std::vector<Shape> detectShapes(int sectorIdx);
    glm::vec4 shapeAABB(const Shape& shape);

private:
    std::vector<WallResult> wallsFromLinedef(const wad::Linedef& linedef);

    WallResult wallFromHeight(float floorHeight, float ceilingHeight, const wad::Vertex& start, const wad::Vertex& end, glm::vec2 texRes,
            glm::vec2 texOff, bool unpegged, WallType type);
    
    void assignMaterial(WallResult& res, std::shared_ptr<Texture> tex);
    void assignMaterial(GroundResult& res, std::shared_ptr<Texture> tex);

    std::vector<const wad::Linedef*> getSectorLinedefs(int sectorIdx);
    bool isLinedefInSector(const wad::Linedef& linedef, int sectorIdx);

    glm::vec4 determineBiggestShape(int& outBiggestIndex, std::vector<Shape>& shapes);
    std::vector<Vertex> getLindefesAsVertices(std::vector<wad::Linedef> linedefs);

    std::shared_ptr<Mesh> triangulatePolygon(std::vector<Vertex>& body, std::vector<std::vector<Vertex>>& holes);
    std::shared_ptr<Mesh> triangulatePolygon(std::vector<Vertex>& body);

    std::pair<GroundResult, GroundResult> makeGroundResult(std::shared_ptr<Mesh> meshFloor, int sectorIdx);
    std::vector<WallResult> optimizeWalls(std::vector<WallResult> meshes);
    std::vector<GroundResult> optimizeGround(std::vector<GroundResult> results);
    // void subdivideSector(int sectorId);
    int windingNumber(const Shape& poly, const wad::Vertex& point); 
    bool isPointInPolygon(const Shape& poly, const wad::Vertex& point);
    bool isShapeInside(const Shape& A, const Shape& B, const glm::vec4& aabb);
    
private:
    const wad::Map& m_map;
    std::unordered_map<Texture*, std::shared_ptr<Material>> m_cachedMaterials; 
    
    std::shared_ptr<Shader> m_vs = nullptr, m_ps = nullptr;
};