#include "mesher.hpp"
#include "glm/common.hpp"
#include "glm/geometric.hpp"
#include "glm/trigonometric.hpp"
#include "nvrhi/nvrhi.h"
#include "wad_manager.hpp"
#include "wad/types.hpp"
#include "engine/core/app.hpp"
#include "glm/ext/vector_float2.hpp"

#include <algorithm>
#include <cstdint>
#include <map>
#include <optional>
#include <unordered_map>
#include <unordered_set>

Mesher::Mesher(const wad::Map& map) : m_map(map) {
    auto assetManager = App::get()->getAssetManager();
    m_vs = assetManager->getShader("shader.hlsl", "VSMain", ShaderType::Vertex, ShaderLanguage::HLSL);
    m_ps = assetManager->getShader("shader.hlsl", "PSMain", ShaderType::Pixel, ShaderLanguage::HLSL);
    m_material = std::make_shared<Material>(m_vs, m_ps);
    m_texSlot = m_material->addTexture("t0");
    m_samplerSlot = m_material->addSampler("s0");
}

bool pointInsideAABB(const glm::vec4& aabb, const glm::vec2& point) {
    return point.x >= aabb.x
        && point.x <= aabb.z
        && point.y >= aabb.y
        && point.y <= aabb.w;
}

std::vector<WallResult> Mesher::generateWalls() {
    std::vector<WallResult> meshes;

    for (const wad::Linedef& linedef : m_map.getLinedefs()) {
        auto vec = wallsFromLinedef(linedef);

        for(const auto& mesh : vec)
            meshes.push_back(mesh);
    }

    return optimizeWalls(meshes);
}

WallResult Mesher::wallFromHeight(float floorHeight, float ceilingHeight, const wad::Vertex& start, const wad::Vertex& end, glm::vec2 texRes,
        glm::vec2 texOff, bool unpegged, WallType type) {

    std::shared_ptr<Mesh> mesh = std::make_shared<Mesh>();

    std::array<glm::vec2, 4> uvs;

    if(type == WallType::MIDDLE_FLOATING) {
        if(!unpegged)
            floorHeight = ceilingHeight - texRes.y;
        else
            ceilingHeight = floorHeight + texRes.y;

        floorHeight += texOff.y;
        ceilingHeight += texOff.y;
    }

    float len = glm::distance(glm::vec2(start.m_xPosition, start.m_yPosition), glm::vec2(end.m_xPosition, end.m_yPosition));
    float height = ceilingHeight - floorHeight;
    float u = len / texRes.x;
    float v = height / texRes.y;
    float ox = texOff.x / texRes.x;
    float oy = texOff.y / texRes.y;

    if(unpegged && type == WallType::LOWER) {
        float sheight = ceilingHeight - floorHeight;
        float sv = sheight / texRes.y;

        uvs[3] = {ox, 1.f - sv + v};
        uvs[0] = {ox, 1.f - sv};
        uvs[2] = {u + ox, 1.f - sv + v};
        uvs[1] = {u + ox, 1.f - sv};
    } else if ((!unpegged && type == WallType::UPPER) || (unpegged && (type == WallType::MIDDLE || type == WallType::MIDDLE_FLOATING))) {
        uvs[3] = {ox, v + oy};
        uvs[0] = {ox, oy};
        uvs[2] = {u + ox, v + oy};
        uvs[1] = {u + ox, oy};
    }
    else if(type == WallType::MIDDLE_FLOATING) {
        // offset is applied on vertices. dont shift uvs
        uvs[3] = {ox, 1.f};
        uvs[0] = {ox, 1.f - v};
        uvs[2] = {u + ox, 1.f};
        uvs[1] = {u + ox, 1.f - v};
    }
    else {
        uvs[3] = {ox, 1.f + oy};
        uvs[0] = {ox, 1.f - v + oy};
        uvs[2] = {u + ox, 1.f + oy};
        uvs[1] = {u + ox, 1.f - v + oy};
    }

    mesh->addVertex(Vertex({start.m_xPosition, floorHeight, start.m_yPosition}, uvs[0]));
    mesh->addVertex(Vertex({end.m_xPosition, floorHeight, end.m_yPosition}, uvs[1]));
    mesh->addVertex(Vertex({end.m_xPosition, ceilingHeight, end.m_yPosition}, uvs[2]));
    mesh->addVertex(Vertex({start.m_xPosition, ceilingHeight, start.m_yPosition}, uvs[3]));

    mesh->addIndex(2);
    mesh->addIndex(1);
    mesh->addIndex(0);
    mesh->addIndex(0);
    mesh->addIndex(3);
    mesh->addIndex(2);

    return {mesh};
}

void Mesher::assignMaterial(WallResult& res, std::shared_ptr<Texture> tex) {
    if(m_cachedMaterials.contains(tex.get())) {
        res.m_material = m_cachedMaterials[tex.get()];
        return;
    }

    std::shared_ptr<MaterialInstance> material = std::make_shared<MaterialInstance>(m_material);
    material->setTexture(m_texSlot, tex);
    material->setSampler(m_samplerSlot, nvrhi::SamplerDesc().setAllFilters(false).setAllAddressModes(nvrhi::SamplerAddressMode::Wrap));
    res.m_material = material;

    m_cachedMaterials[tex.get()] = material;
}

void Mesher::assignMaterial(GroundResult& res, std::shared_ptr<Texture> tex) {
    if(m_cachedMaterials.contains(tex.get())) {
        res.m_material = m_cachedMaterials[tex.get()];
        return;
    }

    std::shared_ptr<MaterialInstance> material = std::make_shared<MaterialInstance>(m_material);
    material->setTexture(m_texSlot, tex);
    res.m_material = material;

    m_cachedMaterials[tex.get()] = material;
}

std::vector<WallResult> Mesher::wallsFromLinedef(const wad::Linedef& linedef) {
    WadManager* manager = WadManager::get();

    const wad::Vertex& start = m_map.getVertices().at(linedef.m_startVertex);
    const wad::Vertex& end = m_map.getVertices().at(linedef.m_endVertex);

    std::optional<wad::Sidedef> frontSide = std::nullopt;
    std::optional<wad::Sidedef> backSide = std::nullopt;
    std::optional<wad::Sector> frontSector = std::nullopt;
    std::optional<wad::Sector> backSector = std::nullopt;

    if(linedef.m_frontSidedef != 0xFFFF) {
        frontSide = m_map.getSidedefs().at(linedef.m_frontSidedef);
        frontSector = m_map.getSectors().at(frontSide->m_sectorNumber);
    }
    if(linedef.m_backSidedef != 0xFFFF) {
        backSide = m_map.getSidedefs().at(linedef.m_backSidedef);
        backSector = m_map.getSectors().at(backSide->m_sectorNumber);
    }

    const bool upperUnpegged = linedef.m_flags & 0x0008;
    const bool lowerUnpegged = linedef.m_flags & 0x0010;

    if(!frontSide)
        return {};

    if(!backSide) {
        if(frontSide->m_middleTextureName != "-") {
            std::shared_ptr<Texture> tex = manager->getTexture(frontSide->m_middleTextureName).m_texture;
            glm::vec2 texOffset = {frontSide->m_xOffset, frontSide->m_yOffset};

            WallResult mesh = wallFromHeight(frontSector->m_floorHeight, frontSector->m_ceilingHeight, start, end, {tex->getWidth(), tex->getHeight()},
                texOffset, upperUnpegged, WallType::MIDDLE);

            assignMaterial(mesh, tex);

            return {mesh};
        }

        return {};
    }

    std::vector<WallResult> meshes;

    if(frontSector->m_ceilingHeight > backSector->m_ceilingHeight && frontSide->m_upperTextureName != "-") {
        std::shared_ptr<Texture> tex = manager->getTexture(frontSide->m_upperTextureName).m_texture;
        glm::vec2 texOffset = {frontSide->m_xOffset, upperUnpegged ? frontSide->m_yOffset : -frontSide->m_yOffset};

        WallResult mesh = wallFromHeight(backSector->m_ceilingHeight, frontSector->m_ceilingHeight, start, end, {tex->getWidth(), tex->getHeight()},
            texOffset, upperUnpegged, WallType::UPPER);

        assignMaterial(mesh, tex);

        meshes.push_back(mesh);
    }


    if(frontSector->m_ceilingHeight < backSector->m_ceilingHeight && backSide->m_upperTextureName != "-") {
        std::shared_ptr<Texture> tex = manager->getTexture(backSide->m_upperTextureName).m_texture;
        glm::vec2 texOffset = {backSide->m_xOffset, upperUnpegged ? backSide->m_yOffset : -backSide->m_yOffset};

        WallResult mesh = wallFromHeight(frontSector->m_ceilingHeight, backSector->m_ceilingHeight, end, start, {tex->getWidth(), tex->getHeight()},
            texOffset, upperUnpegged, WallType::UPPER);

        assignMaterial(mesh, tex);

        meshes.push_back(mesh);
    }


    if(frontSector->m_floorHeight < backSector->m_floorHeight && frontSide->m_lowerTextureName != "-") {
        std::shared_ptr<Texture> tex = manager->getTexture(frontSide->m_lowerTextureName).m_texture;
        glm::vec2 texOffset = {frontSide->m_xOffset, frontSide->m_yOffset};

        WallResult mesh = wallFromHeight(frontSector->m_floorHeight, backSector->m_floorHeight, start, end, {tex->getWidth(), tex->getHeight()},
            texOffset, lowerUnpegged, WallType::LOWER);

        assignMaterial(mesh, tex);

        meshes.push_back(mesh);
    }


    if(frontSector->m_floorHeight > backSector->m_floorHeight && backSide->m_lowerTextureName != "-") {
        std::shared_ptr<Texture> tex = manager->getTexture(backSide->m_lowerTextureName).m_texture;
        glm::vec2 texOffset = {backSide->m_xOffset, backSide->m_yOffset}; //check this for bugs

        WallResult mesh = wallFromHeight(backSector->m_floorHeight, frontSector->m_floorHeight, end, start, {tex->getWidth(), tex->getHeight()},
            texOffset, lowerUnpegged, WallType::LOWER);

        assignMaterial(mesh, tex);

        meshes.push_back(mesh);
    }


    if(frontSide->m_middleTextureName != "-") {
        std::shared_ptr<Texture> tex = manager->getTexture(frontSide->m_middleTextureName).m_texture;
        glm::vec2 texOffset = {frontSide->m_xOffset, frontSide->m_yOffset};

        float floor = std::max(frontSector->m_floorHeight, backSector->m_floorHeight);
        float ceiling = std::min(frontSector->m_ceilingHeight, backSector->m_ceilingHeight);

        WallResult mesh = wallFromHeight(floor, ceiling, start, end, {tex->getWidth(), tex->getHeight()},
            texOffset, lowerUnpegged, WallType::MIDDLE_FLOATING);

        assignMaterial(mesh, tex);

        meshes.push_back(mesh);
    }


    if(backSide->m_middleTextureName != "-") {
        std::shared_ptr<Texture> tex = manager->getTexture(backSide->m_middleTextureName).m_texture;
        glm::vec2 texOffset = {backSide->m_xOffset, backSide->m_yOffset};

        float floor = std::max(frontSector->m_floorHeight, backSector->m_floorHeight);
        float ceiling = std::min(frontSector->m_ceilingHeight, backSector->m_ceilingHeight);

        WallResult mesh = wallFromHeight(floor, ceiling, end, start, {tex->getWidth(), tex->getHeight()},
            texOffset, lowerUnpegged, WallType::MIDDLE_FLOATING);

        assignMaterial(mesh, tex);

        meshes.push_back(mesh);
    }

    return meshes;
}

std::pair<GroundResult, GroundResult> Mesher::makeGroundResult(std::shared_ptr<Mesh> meshFloor, int sectorIdx) {
    GroundResult resultFloor;
    resultFloor.m_ceiling = false;
    GroundResult resultCeiling;
    resultCeiling.m_ceiling = true;

    resultFloor.m_mesh = meshFloor;
    auto meshCeiling = std::make_shared<Mesh>();
    meshCeiling->setVertices(meshFloor->getVertices());
    meshCeiling->getIndices().insert(meshCeiling->getIndices().end(), meshFloor->getIndices().rbegin(), meshFloor->getIndices().rend());
    resultCeiling.m_mesh = meshCeiling;

    const wad::Sector& sector = m_map.getSectors()[sectorIdx];

    resultFloor.m_height = sector.m_floorHeight;
    resultCeiling.m_height = sector.m_ceilingHeight;

    if(sector.m_floorTextureName != "-")
        assignMaterial(resultFloor,  WadManager::get()->getTexture(sector.m_floorTextureName).m_texture);

    if(sector.m_ceilingTextureName != "-")
        assignMaterial(resultCeiling,  WadManager::get()->getTexture(sector.m_ceilingTextureName).m_texture);

    return {resultFloor, resultCeiling};
}


//TODO: remove all shared vertices and retriangulate
std::vector<WallResult> Mesher::optimizeWalls(std::vector<WallResult> meshes) {
    std::vector<WallResult> out;

    std::unordered_map<std::shared_ptr<MaterialInstance>, std::vector<WallResult>> materialMeshes;

    for(const auto& mesh : meshes) {
        materialMeshes[mesh.m_material].push_back(mesh);
    }


    for(auto& pair : materialMeshes) {
        auto& vec = pair.second;

        WallResult res;
        std::shared_ptr<Mesh> mesh = std::make_shared<Mesh>();
        res.m_mesh = mesh;
        res.m_material = pair.first;

        for(const auto& oldMesh : vec) {

            for(uint32_t idx : oldMesh.m_mesh->getIndices()) {
                mesh->getIndices().push_back(idx + mesh->getVertices().size());
            }

            mesh->getVertices().insert(mesh->getVertices().end(), oldMesh.m_mesh->getVertices().begin(), oldMesh.m_mesh->getVertices().end());
        }

        mesh->build(App::get()->getDeviceManager(), true);

        out.push_back(res);
    }

    return out;
}


//TODO: remove all shared vertices and retriangulate
std::vector<GroundResult> Mesher::optimizeGround(std::vector<GroundResult> results) {
    std::vector<GroundResult> out;

    std::map<std::pair<MaterialInstance*, bool>, std::vector<GroundResult>> groundMeshes;

    for(const auto& result : results) {
        groundMeshes[{result.m_material.get(), result.m_ceiling}].push_back(result);
    }

    for(auto& pair : groundMeshes) {
        std::vector<GroundResult>& vec = pair.second;

        GroundResult result;

        std::shared_ptr<Mesh> mesh = std::make_shared<Mesh>();

        result.m_material = vec.at(0).m_material;
        result.m_height = vec.at(0).m_height;
        result.m_ceiling = vec.at(0).m_ceiling;

        for(const auto& oldGround : vec) {

            for(uint32_t idx : oldGround.m_mesh->getIndices()) {
                mesh->getIndices().push_back(idx + mesh->getVertices().size());
            }

            for(Vertex& vert : oldGround.m_mesh->getVertices()) {
                vert.m_position.y = oldGround.m_height;
                mesh->getVertices().push_back(vert);
            }
        }

        mesh->build(App::get()->getDeviceManager(), true);
        result.m_mesh = mesh;

        out.push_back(result);
    }

    return out;
}

Graph Mesher::buildGraph(int sectorIdx) {
    Graph graph;

    auto linedefs = getSectorLinedefsExcludeInner(sectorIdx);

    for(const wad::Linedef* line : linedefs) {
        graph.m_list.emplace_back();
        graph.m_list.emplace_back();
        HalfEdge& ha = graph.m_list[graph.m_list.size()-2]; ha.m_linedef = line;
        HalfEdge& hb = graph.m_list[graph.m_list.size()-1]; hb.m_linedef = line;
        {
            const wad::Vertex& a = m_map.getVertices()[line->m_startVertex];
            const wad::Vertex& b = m_map.getVertices()[line->m_endVertex];
            float dx = b.m_xPosition - a.m_xPosition;
            float dy = b.m_yPosition - a.m_yPosition;
            float angle = glm::degrees(atan2f(dy, dx));
            ha.m_angle = angle;
            ha.m_from = line->m_startVertex;
            ha.m_to = line->m_endVertex;
            graph.m_mapping[line->m_startVertex].push_back(graph.m_list.size() - 2);
        }
        {
            const wad::Vertex& a = m_map.getVertices()[line->m_endVertex];
            const wad::Vertex& b = m_map.getVertices()[line->m_startVertex];
            float dx = b.m_xPosition - a.m_xPosition;
            float dy = b.m_yPosition - a.m_yPosition;
            float angle = glm::degrees(atan2f(dy, dx));
            hb.m_angle = angle;
            hb.m_from = line->m_endVertex;
            hb.m_to = line->m_startVertex;
            graph.m_mapping[line->m_endVertex].push_back(graph.m_list.size() - 1);
        }

        ha.m_twin = graph.m_list.size() - 1;
        hb.m_twin = graph.m_list.size() - 2;
    }

    for(auto& pair : graph.m_mapping) {
        std::sort(pair.second.begin(), pair.second.end(), [&](size_t first, size_t second) { return graph.m_list[first].m_angle < graph.m_list[second].m_angle; });
    }

    return graph;
}

std::vector<Shape> Mesher::detectShapesNew(int sectorIdx)
{
    Graph graph = buildGraph(sectorIdx);

    for(auto& he : graph.m_list) {
        uint16_t vertex = he.m_to;
        auto& outgoing = graph.m_mapping[vertex];
        for(size_t i = 0; i < outgoing.size(); i++) {
            if(outgoing[i] != he.m_twin) continue;
            he.m_next = outgoing[(i+1)%outgoing.size()];
            break;
        }
    }

    std::unordered_set<Shape> set;

    for(auto& he : graph.m_list) {
        if(he.m_visited) continue;
        Shape shape;
        HalfEdge* current = &he;
        do {
            current->m_visited = true;
            shape.m_vertices.push_back(current->m_from);
            current = &graph.m_list[current->m_next];
        }
        while(current != &he);

        shape.m_aabb = {std::numeric_limits<float>::max(), std::numeric_limits<float>::max(), -std::numeric_limits<float>::max(), -std::numeric_limits<float>::max()};
        float area = 0.0f;

        for (size_t i = 0; i < shape.m_vertices.size(); ++i)
        {
            const wad::Vertex& a =
                m_map.getVertices()[shape.m_vertices[i]];

            const wad::Vertex& b =
                m_map.getVertices()[
                    shape.m_vertices[
                        (i + 1) % shape.m_vertices.size()
                    ]
                ];

            area +=
                (float)a.m_xPosition * (float)b.m_yPosition -
                (float)b.m_xPosition * (float)a.m_yPosition;

            shape.m_aabb.x = glm::min(shape.m_aabb.x, (float)a.m_xPosition);
            shape.m_aabb.y = glm::min(shape.m_aabb.y, (float)a.m_yPosition);

            shape.m_aabb.z = glm::max(shape.m_aabb.z, (float)a.m_xPosition);
            shape.m_aabb.w = glm::max(shape.m_aabb.w, (float)a.m_yPosition);
        }

        area *= 0.5f;
        shape.m_area = area;

        set.insert(std::move(shape));
    }

    std::vector<Shape> faces;
    faces.reserve(set.size());
    for (auto it = set.begin(); it != set.end(); ) {
        faces.push_back(std::move(set.extract(it++).value()));
    }

    determineUselessShapes(faces, graph, sectorIdx);

    return faces;
}

std::vector<std::shared_ptr<ShapeNewTreeNode>> Mesher::buildTrees(std::vector<Shape>& shapes) {
    std::unordered_map<const Shape*, std::shared_ptr<ShapeNewTreeNode>> map;

    for(size_t i = 0; i < shapes.size(); i++) {
        const Shape* ptr = &shapes[i];
        auto tree = std::make_shared<ShapeNewTreeNode>(ptr);
        map[ptr] = tree;
    }

    std::sort(shapes.begin(), shapes.end(), [](auto& shape1, auto& shape2) { return std::abs(shape1.m_area) < std::abs(shape2.m_area); });

    for(size_t i = 1; i < shapes.size(); i++) {
        auto& shape1 = shapes[i];
        for(int64_t j = i-1; j >= 0; j--) {
            auto& shape2 = shapes[j];
            auto nodeShape2 = map[&shape2];
            if(nodeShape2->m_parent) continue;
            if(!shape1.contains(shape2, m_map)) continue;
            auto nodeShape1 = map[&shape1];

            nodeShape1->m_children.push_back(nodeShape2);
            nodeShape2->m_parent = nodeShape1.get();
        }
    }

    std::vector<std::shared_ptr<ShapeNewTreeNode>> roots;
    for(auto& pair : map) {
        if(pair.second->m_parent != nullptr) continue;
        roots.push_back(pair.second);
    }

    return roots;
}

std::vector<GroundResult> Mesher::generateGroundNew() {
    std::vector<GroundResult> meshes;

    int size = m_map.getSectors().size();

    for(int secIdx = 0; secIdx < m_map.getSectors().size(); secIdx++) {
        std::vector<Shape> shapes = detectShapesNew(secIdx);
        auto trees = buildTrees(shapes);
        for(auto& tree : trees) {
            std::vector<std::pair<const Shape*, std::vector<const Shape*>>> pairs;
            buildShapesWithHoles(tree, pairs);
            for(auto& shapeWithHoles : pairs) {
                auto mesh = triangulateShapeNew(shapeWithHoles.first, shapeWithHoles.second);
                if(!mesh) {
                    std::cout << "Failed to trianglulate shape!" << std::endl;
                    continue;
                }
                auto pair = makeGroundResult(mesh, secIdx);
                meshes.push_back(pair.first);
                meshes.push_back(pair.second);
            }
        }
    }

    return optimizeGround(meshes);
}

void Mesher::buildShapesWithHoles(std::shared_ptr<ShapeNewTreeNode>& tree, std::vector<std::pair<const Shape*, std::vector<const Shape*>>>& res) {
    std::pair<const Shape*, std::vector<const Shape*>> pair;
    pair.first = tree->m_shape;

    for(auto& child : tree->m_children) {
        pair.second.push_back(child->m_shape);
        for(auto& child2 : child->m_children) {
            buildShapesWithHoles(child2, res);
        }
    }

    res.push_back(std::move(pair));
}

bool Shape::contains(const Shape& other, const wad::Map& map) const {
    if(std::abs(other.m_area) > std::abs(m_area)) return false;

    if(
        !pointInsideAABB(m_aabb, {other.aabbLeft(), other.aabbBottom()}) ||
        !pointInsideAABB(m_aabb, {other.aabbLeft(), other.aabbTop()}) ||
        !pointInsideAABB(m_aabb, {other.aabbRight(), other.aabbBottom()}) ||
        !pointInsideAABB(m_aabb, {other.aabbRight(), other.aabbTop()})
    ) {
        return false;
    }

    for(uint16_t vertex : other.m_vertices) {
        const wad::Vertex& vert = map.getVertices()[vertex];
        if(!containsPoint({vert.m_xPosition, vert.m_yPosition}, map)) return false;
    }
    return true;
}

bool Shape::containsPoint(const glm::vec2& point, const wad::Map& map) const {
    constexpr float EPS = 1e-6f;

    auto pointOnSegment = [&](float px, float py,
                              float x0, float y0,
                              float x1, float y1) -> bool
    {
        float dx = x1 - x0;
        float dy = y1 - y0;

        float cross = (px - x0) * dy - (py - y0) * dx;
        if (std::abs(cross) > EPS)
            return false;

        float dot = (px - x0) * (px - x1) +
                    (py - y0) * (py - y1);

        return dot <= EPS;
    };

    bool inside = false;

    int count = (int)m_vertices.size();

    for (int i = 0, j = count - 1; i < count; j = i++) {
        const wad::Vertex& va = map.getVertices()[m_vertices[j]];
        const wad::Vertex& vb = map.getVertices()[m_vertices[i]];

        float x0 = va.m_xPosition;
        float y0 = va.m_yPosition;
        float x1 = vb.m_xPosition;
        float y1 = vb.m_yPosition;

        float px = point.x;
        float py = point.y;

        
        if (pointOnSegment(px, py, x0, y0, x1, y1))
            return true;

        
        bool intersects =
            ((y0 > py) != (y1 > py)) &&
            (px < (x1 - x0) * (py - y0) / (y1 - y0) + x0);

        if (intersects)
            inside = !inside;
    }

    return inside;
}

std::vector<Vertex> Shape::getVertices(const wad::Map& map) const {
    std::vector<Vertex> ret;
    for(uint16_t vertex : m_vertices) {
        auto& vert = map.getVertices()[vertex];
        ret.emplace_back(Vertex{{vert.m_xPosition, 0, vert.m_yPosition}});
    }
    return ret;
}

std::vector<const wad::Linedef*> Mesher::getSectorLinedefsExcludeInner(int sectorIdx) {
    std::vector<const wad::Linedef*> linedefs;

    for(const wad::Linedef& linedef : m_map.getLinedefs()) {
        if(isLinedefInSectorExcludeInner(linedef, sectorIdx))
            linedefs.push_back(&linedef);
    }

    return linedefs;
}

bool Mesher::isLinedefInSectorExcludeInner(const wad::Linedef& linedef, int sectorIdx) {
    if(linedef.m_frontSidedef != 0xFFFF) {
        const wad::Sidedef& front = m_map.getSidedefs()[linedef.m_frontSidedef];
        if(front.m_sectorNumber == sectorIdx) {
            if(linedef.m_backSidedef == 0xFFFF) return true;
            const wad::Sidedef& back = m_map.getSidedefs()[linedef.m_backSidedef];
            if(back.m_sectorNumber == sectorIdx) return false; // don't return lines that have both sides as the sector. basically they're useless linedefs
            return true;
        }
    }
    if(linedef.m_backSidedef == 0xFFFF) return false;

    const wad::Sidedef& back = m_map.getSidedefs()[linedef.m_backSidedef];

    if(back.m_sectorNumber == sectorIdx) return true;
    return false;
}

std::shared_ptr<Mesh> Mesher::triangulateShapeNew(const Shape* shape, const std::vector<const Shape*>& holes) {
    std::vector<std::vector<Vertex>> polygon;

    polygon.push_back(shape->getVertices(m_map));

    for(auto& hole : holes) {
        polygon.push_back(hole->getVertices(m_map));
    }

    std::vector<uint32_t> indices = mapbox::earcut<uint32_t>(polygon);
    if(indices.empty()) return nullptr;
    std::reverse(indices.begin(), indices.end());

    std::shared_ptr<Mesh> mesh = std::make_shared<Mesh>();
    mesh->setIndices(std::move(indices));

    for(auto& poly : polygon) {
        mesh->getVertices().insert(mesh->getVertices().end(), poly.begin(), poly.end());
    }

    for(Vertex& vert : mesh->getVertices())
        vert.m_texCoord = {vert.m_position.x / 64.f, vert.m_position.z / 64.f};

    return mesh;
}

void Mesher::determineUselessShapes(std::vector<Shape>& shapes, Graph& graph, int sectorIdx) {
    // for(auto& shape : shapes) {
    //     bool allUseless = true;
    //     for(int i = -1; i < (int)shape.m_vertices.size() - 1; i++) {
    //         uint16_t start = i == -1 ? shape.m_vertices.back() : shape.m_vertices[i];
    //         uint16_t end = shape.m_vertices[i+1];
    //         // uint16_t start = shape.m_vertices.back();
    //         // uint16_t end = shape.m_vertices.front();
    //         const wad::Linedef* culprit = nullptr;

    //         for(size_t idx : graph.m_mapping.at(start)) {
    //             auto& node = graph.m_list[idx];
    //             if(node.m_to != end) continue;
    //             culprit = node.m_linedef;
    //             break;
    //         }

    //         assert(culprit);

    //         const wad::Vertex& v1 = m_map.getVertices()[culprit->m_startVertex];
    //         const wad::Vertex& v2 = m_map.getVertices()[culprit->m_endVertex];
    //         glm::vec2 mid = {(v1.m_xPosition + v2.m_xPosition) * 0.5f,(v1.m_yPosition + v2.m_yPosition) * 0.5f};
    //         glm::vec2 edge = {v2.m_xPosition - v1.m_xPosition,v2.m_yPosition - v1.m_yPosition};
    //         float len = std::sqrt(edge.x * edge.x + edge.y * edge.y);
    //         glm::vec2 dir = {edge.x / len,edge.y / len};
    //         glm::vec2 rightNormal = {dir.y,-dir.x};
    //         glm::vec2 leftNormal = {-dir.y,dir.x};
    //         constexpr float eps = 0.1f;
    //         glm::vec2 rightProbe = {mid.x + rightNormal.x * eps,mid.y + rightNormal.y * eps};
    //         glm::vec2 leftProbe = {mid.x + leftNormal.x * eps,mid.y + leftNormal.y * eps};

    //         uint16_t sidedef = 0xFFFF;

    //         if(shape.containsPoint(rightProbe, m_map)) {
    //             sidedef = culprit->m_frontSidedef;
    //         }
    //         else if(shape.containsPoint(leftProbe, m_map)) {
    //             sidedef = culprit->m_backSidedef;
    //         }
    //         else {
    //             assert(false && "Should be unreachable");
    //         }

    //         if(sidedef != 0xFFFF && m_map.m_sidedefs[sidedef].m_sectorNumber == sectorIdx) {
    //             allUseless = false;
    //             break;
    //         }
    //     }
    //     if(allUseless) shape.m_kind = Shape::Kind::Hole;
    // }
    std::sort(shapes.begin(), shapes.end(), [](auto& shape1, auto& shape2) { return std::abs(shape1.m_area) < std::abs(shape2.m_area); });

    for(auto& shape : shapes) {
        if(shape.m_vertices.size() < 3) {
            shape.m_kind = Shape::Kind::Useless;
            std::cout << std::format("Shape has less than 3 vertices! Sector: {}\n", sectorIdx);
            for(uint16_t vertex : shape.m_vertices) {
                const wad::Vertex& v = m_map.getVertices()[vertex];
                std::cout << std::format("{} {}, ", v.m_xPosition, v.m_yPosition);
            }
            std::cout << std::endl;
            continue;
        }
        // bool allUseless = true;
        // for(int i = -1; i < (int)shape.m_vertices.size() - 1; i++) {
        //     uint16_t from = i == -1 ? shape.m_vertices.back() : shape.m_vertices[i];
        //     uint16_t to = shape.m_vertices[i+1];
            uint16_t from = shape.m_vertices.back();
            uint16_t to = shape.m_vertices.front();
            const wad::Linedef* culprit = nullptr;
            for(size_t idx : graph.m_mapping.at(from)) {
                const HalfEdge& edge = graph.m_list[idx];
                if(edge.m_to != to) continue;
                culprit = edge.m_linedef;
                break;
            }
            assert(culprit);
            bool sameDirection = from == culprit->m_startVertex;
            bool ccw = shape.m_area > 0;

            uint16_t interior = 0;
            if(ccw) {
                interior = sameDirection ? culprit->m_backSidedef : culprit->m_frontSidedef;
            }
            else {
                interior = sameDirection ? culprit->m_frontSidedef : culprit->m_backSidedef;
            }

            if(interior == 0xFFFF || m_map.getSidedefs()[interior].m_sectorNumber != sectorIdx) {
                shape.m_kind = Shape::Kind::Hole;
            }

            // if(interior != 0xFFFF && m_map.m_sidedefs[interior].m_sectorNumber == sectorIdx) {
            //     allUseless = false;
            //     break;
            // }
        // }
        // if(allUseless) shape.m_kind = Shape::Kind::Hole;
    }

    for(size_t i = 1; i < shapes.size(); i++) {
        auto& shape1 = shapes[i];
        if(shape1.m_kind != Shape::Kind::Shape) continue;
        for(int64_t j = i-1; j >= 0; j--) {
            auto& shape2 = shapes[j];
            if(shape2.m_kind != Shape::Kind::Shape || !shape1.sharesAnyVertices(shape2)) continue;
            shape2.m_kind = Shape::Kind::Useless;
        }
    }

    std::erase_if(shapes, [](const Shape& shape){ return shape.m_kind == Shape::Kind::Useless; });
}