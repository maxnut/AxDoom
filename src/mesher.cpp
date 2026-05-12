#include "mesher.hpp"
#include "glm/geometric.hpp"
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
}

bool pointInsideAABB(const glm::vec4& aabb, const glm::vec2& point) {
    return point.x >= aabb.x
        && point.x <= aabb.z
        && point.y >= aabb.y
        && point.y <= aabb.w;
}

std::vector<WallResult> Mesher::generateWalls() {
    std::vector<WallResult> meshes;

    for (const wad::Linedef& linedef : m_map.m_linedefs) {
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

    mesh->build(App::get()->getDeviceManager(), true);

    return {mesh};
}

void Mesher::assignMaterial(WallResult& res, std::shared_ptr<Texture> tex) {
    if(m_cachedMaterials.contains(tex.get())) {
        res.m_material = m_cachedMaterials[tex.get()];
        return;
    }

    std::shared_ptr<Material> material = std::make_shared<Material>(m_vs, m_ps);
    material->addTextureWithSampler(0, tex->getHandle(), nvrhi::SamplerDesc().setAllFilters(false).setAllAddressModes(nvrhi::SamplerAddressMode::Wrap));
    material->build();
    res.m_material = material;

    m_cachedMaterials[tex.get()] = material;
}

void Mesher::assignMaterial(GroundResult& res, std::shared_ptr<Texture> tex) {
    if(m_cachedMaterials.contains(tex.get())) {
        res.m_material = m_cachedMaterials[tex.get()];
        return;
    }

    std::shared_ptr<Material> material = std::make_shared<Material>(m_vs, m_ps);
    material->addTextureWithSampler(0, tex->getHandle(), nvrhi::SamplerDesc().setAllFilters(false).setAllAddressModes(nvrhi::SamplerAddressMode::Wrap));
    material->build();
    res.m_material = material;

    m_cachedMaterials[tex.get()] = material;
}

std::vector<WallResult> Mesher::wallsFromLinedef(const wad::Linedef& linedef) {
    WadManager* manager = WadManager::get();

    const wad::Vertex& start = m_map.m_vertices.at(linedef.m_startVertex);
    const wad::Vertex& end = m_map.m_vertices.at(linedef.m_endVertex);

    std::optional<wad::Sidedef> frontSide = std::nullopt;
    std::optional<wad::Sidedef> backSide = std::nullopt;
    std::optional<wad::Sector> frontSector = std::nullopt;
    std::optional<wad::Sector> backSector = std::nullopt;

    if(linedef.m_frontSidedef != 0xFFFF) {
        frontSide = m_map.m_sidedefs.at(linedef.m_frontSidedef);
        frontSector = m_map.m_sectors.at(frontSide->m_sectorNumber);
    }
    if(linedef.m_backSidedef != 0xFFFF) {
        backSide = m_map.m_sidedefs.at(linedef.m_backSidedef);
        backSector = m_map.m_sectors.at(backSide->m_sectorNumber);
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
    meshCeiling->build(App::get()->getDeviceManager(), true);
    resultCeiling.m_mesh = meshCeiling;

    const wad::Sector& sector = m_map.m_sectors[sectorIdx];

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

    std::unordered_map<std::shared_ptr<Material>, std::vector<WallResult>> materialMeshes;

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

    std::map<std::pair<Material*, bool>, std::vector<GroundResult>> groundMeshes;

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

Mesher::Graph Mesher::buildGraph(int sectorIdx) {
    Graph graph;

    auto linedefs = getSectorLinedefsExcludeInner(sectorIdx);

    for(const wad::Linedef* line : linedefs) {
        graph[line->m_startVertex].push_back({line->m_endVertex, line});
        graph[line->m_endVertex].push_back({line->m_startVertex, line});
    }

    return graph;
}

struct DFSFrame {
    uint16_t current;
    uint16_t parent;
    size_t nextIndex;
};

std::vector<ShapeNew> Mesher::detectShapesNew(int sectorIdx)
{
    Graph graph = buildGraph(sectorIdx);

    std::unordered_set<ShapeNew> uniqueShapes;
    std::unordered_set<uint16_t> processedRoots;

    for (const auto& [startVertex, _] : graph) {
        if (processedRoots.contains(startVertex))
            continue;

        std::vector<ShapeNew> detected;

        std::vector<DFSFrame> stack;
        std::vector<uint16_t> path;

        std::unordered_map<uint16_t, size_t> pathIndices;

        stack.push_back({ startVertex, 0xFFFF, 0 });

        while (!stack.empty()) {
            DFSFrame& frame = stack.back();
            uint16_t current = frame.current;

            // first visit
            if (frame.nextIndex == 0) {
                pathIndices[current] = path.size();
                path.push_back(current);
            }

            const auto& connections = graph.at(current);

            // finished node
            if (frame.nextIndex >= connections.size())
            {
                pathIndices.erase(current);
                path.pop_back();
                stack.pop_back();
                continue;
            }

            uint16_t next = connections[frame.nextIndex++].m_vertex;
            
            if (next == frame.parent)
                continue;

            // cycle found
            auto it = pathIndices.find(next);
            if (it != pathIndices.end()) {
                ShapeNew shape;

                size_t cycleStart = it->second;

                for (size_t i = cycleStart; i < path.size(); ++i)
                    shape.m_vertices.push_back(path[i]);

                uniqueShapes.insert(std::move(shape));
                continue;
            }

            stack.push_back({ next, current, 0 });
        }

        processedRoots.insert(startVertex);
    }

    std::vector<ShapeNew> result;
    result.reserve(uniqueShapes.size());

    for (auto it = uniqueShapes.begin(); it != uniqueShapes.end(); ) {
        ShapeNew sha = std::move(uniqueShapes.extract(it++).value());

        sha.m_aabb = {std::numeric_limits<float>::max(), std::numeric_limits<float>::max(), -std::numeric_limits<float>::max(), -std::numeric_limits<float>::max()};

        for(uint16_t vertex : sha.m_vertices) {
            const wad::Vertex& vert = m_map.m_vertices[vertex];

            sha.m_aabb.x = glm::min(sha.m_aabb.x, (float)vert.m_xPosition);
            sha.m_aabb.y = glm::min(sha.m_aabb.y, (float)vert.m_yPosition);

            sha.m_aabb.z = glm::max(sha.m_aabb.z, (float)vert.m_xPosition);
            sha.m_aabb.w = glm::max(sha.m_aabb.w, (float)vert.m_yPosition);
        }

        result.push_back(sha);
    }

    determineUselessShapes(result, graph, sectorIdx);

    return result;
}

std::vector<std::shared_ptr<ShapeNewTreeNode>> Mesher::buildTrees(std::vector<ShapeNew>& shapes) {
    std::unordered_map<const ShapeNew*, std::shared_ptr<ShapeNewTreeNode>> map;

    for(size_t i = 0; i < shapes.size(); i++) {
        const ShapeNew* ptr = &shapes[i];
        auto tree = std::make_shared<ShapeNewTreeNode>(ptr);
        map[ptr] = tree;
    }

    std::sort(shapes.begin(), shapes.end(), [](auto& shape1, auto& shape2) { return shape1.size() < shape2.size(); });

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
            shape1.m_useless = shape2.m_useless;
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

    int size = m_map.m_sectors.size();

    for(int secIdx = 0; secIdx < m_map.m_sectors.size(); secIdx++) {
        std::vector<ShapeNew> shapes = detectShapesNew(secIdx);
        auto trees = buildTrees(shapes);
        for(auto& tree : trees) {
            std::vector<std::pair<const ShapeNew*, std::vector<const ShapeNew*>>> pairs;
            buildShapesWithHoles(tree, pairs);
            for(auto& shapeWithHoles : pairs) {
                auto pair = makeGroundResult(triangulateShapeNew(shapeWithHoles.first, shapeWithHoles.second), secIdx);
                meshes.push_back(pair.first);
                meshes.push_back(pair.second);
            }
        }
    }

    return optimizeGround(meshes);
}

void Mesher::buildShapesWithHoles(std::shared_ptr<ShapeNewTreeNode>& tree, std::vector<std::pair<const ShapeNew*, std::vector<const ShapeNew*>>>& res) {
    std::pair<const ShapeNew*, std::vector<const ShapeNew*>> pair;
    pair.first = tree->m_shape;

    for(auto& child : tree->m_children) {
        pair.second.push_back(child->m_shape);
        for(auto& child2 : child->m_children) {
            buildShapesWithHoles(child2, res);
        }
    }

    res.push_back(std::move(pair));
}

bool ShapeNew::contains(const ShapeNew& other, const wad::Map& map) const {
    if(
        !pointInsideAABB(m_aabb, {other.aabbLeft(), other.aabbBottom()}) ||
        !pointInsideAABB(m_aabb, {other.aabbLeft(), other.aabbTop()}) ||
        !pointInsideAABB(m_aabb, {other.aabbRight(), other.aabbBottom()}) ||
        !pointInsideAABB(m_aabb, {other.aabbRight(), other.aabbTop()})
    ) {
        return false;
    }

    for(uint16_t vertex : other.m_vertices) {
        const wad::Vertex& vert = map.m_vertices[vertex];
        if(!containsPoint({vert.m_xPosition, vert.m_yPosition}, map)) return false;
    }
    return true;
}

bool ShapeNew::containsPoint(const glm::vec2& point, const wad::Map& map) const {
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
        const wad::Vertex& va = map.m_vertices[m_vertices[j]];
        const wad::Vertex& vb = map.m_vertices[m_vertices[i]];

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

std::vector<Vertex> ShapeNew::getVertices(const wad::Map& map) const {
    std::vector<Vertex> ret;
    for(uint16_t vertex : m_vertices) {
        auto& vert = map.m_vertices[vertex];
        ret.emplace_back(Vertex{{vert.m_xPosition, 0, vert.m_yPosition}});
    }
    return ret;
}

std::vector<const wad::Linedef*> Mesher::getSectorLinedefsExcludeInner(int sectorIdx) {
    std::vector<const wad::Linedef*> linedefs;

    for(const wad::Linedef& linedef : m_map.m_linedefs) {
        if(isLinedefInSectorExcludeInner(linedef, sectorIdx))
            linedefs.push_back(&linedef);
    }

    return linedefs;
}

bool Mesher::isLinedefInSectorExcludeInner(const wad::Linedef& linedef, int sectorIdx) {
    if(linedef.m_frontSidedef != 0xFFFF) {
        const wad::Sidedef& front = m_map.m_sidedefs[linedef.m_frontSidedef];
        if(front.m_sectorNumber == sectorIdx) {
            if(linedef.m_backSidedef == 0xFFFF) return true;
            const wad::Sidedef& back = m_map.m_sidedefs[linedef.m_backSidedef];
            if(back.m_sectorNumber == sectorIdx) return false; // don't return lines that have both sides as the sector. basically they're useless linedefs
            return true;
        }
    }
    if(linedef.m_backSidedef == 0xFFFF) return false;

    const wad::Sidedef& back = m_map.m_sidedefs[linedef.m_backSidedef];

    if(back.m_sectorNumber == sectorIdx) return true;
    return false;
}

std::shared_ptr<Mesh> Mesher::triangulateShapeNew(const ShapeNew* shape, const std::vector<const ShapeNew*>& holes) {
    std::vector<std::vector<Vertex>> polygon;

    polygon.push_back(shape->getVertices(m_map));

    for(auto& hole : holes) {
        polygon.push_back(hole->getVertices(m_map));
    }

    std::vector<uint32_t> indices = mapbox::earcut<uint32_t>(polygon);
    if(indices.empty()) return nullptr;
    std::reverse(indices.begin(), indices.end());

    std::shared_ptr<Mesh> mesh = std::make_shared<Mesh>();
    mesh->setIndices(indices);

    for(auto& poly : polygon) {
        mesh->getVertices().insert(mesh->getVertices().end(), poly.begin(), poly.end());
    }

    for(Vertex& vert : mesh->getVertices())
        vert.m_texCoord = {vert.m_position.x / 64.f, vert.m_position.z / 64.f};

    mesh->build(App::get()->getDeviceManager(), true);

    return mesh;
}

void Mesher::determineUselessShapes(std::vector<ShapeNew>& shapes, Graph& graph, int sectorIdx) {
    for(auto& shape : shapes) {
        for(int i = -1; i < (int)shape.m_vertices.size() - 1; i++) {
            uint16_t start = i == -1 ? shape.m_vertices.back() : shape.m_vertices[i];
            uint16_t end = shape.m_vertices[i+1];
            const wad::Linedef* culprit = nullptr;

            for(GraphNode& node : graph.at(start)) {
                if(node.m_vertex != end) continue;
                culprit = node.m_linedef;
                break;
            }

            assert(culprit);

            const wad::Vertex& v1 = m_map.m_vertices[culprit->m_startVertex];
            const wad::Vertex& v2 = m_map.m_vertices[culprit->m_endVertex];
            glm::vec2 mid = {(v1.m_xPosition + v2.m_xPosition) * 0.5f,(v1.m_yPosition + v2.m_yPosition) * 0.5f};
            glm::vec2 edge = {v2.m_xPosition - v1.m_xPosition,v2.m_yPosition - v1.m_yPosition};
            float len = std::sqrt(edge.x * edge.x + edge.y * edge.y);
            glm::vec2 dir = {edge.x / len,edge.y / len};
            glm::vec2 rightNormal = {dir.y,-dir.x};
            glm::vec2 leftNormal = {-dir.y,dir.x};
            constexpr float eps = 1.0f;
            glm::vec2 rightProbe = {mid.x + rightNormal.x * eps,mid.y + rightNormal.y * eps};
            glm::vec2 leftProbe = {mid.x + leftNormal.x * eps,mid.y + leftNormal.y * eps};

            uint16_t sidedef = 0xFFFF;

            if(shape.containsPoint(rightProbe, m_map)) {
                sidedef = culprit->m_frontSidedef;
            }
            else if(shape.containsPoint(leftProbe, m_map)) {
                sidedef = culprit->m_backSidedef;
            }
            else {
                assert(false && "Should be unreachable");
            }

            if(sidedef == 0xFFFF || m_map.m_sidedefs[sidedef].m_sectorNumber != sectorIdx) {
                shape.m_useless = true;
                break;
            }
        }
    }

    std::sort(shapes.begin(), shapes.end(), [](auto& shape1, auto& shape2) { return shape1.size() < shape2.size(); });

    // for(size_t i = 1; i < shapes.size(); i++) {
    //     auto& shape1 = shapes[i];
    //     if(shape1.m_useless) continue;
    //     for(int64_t j = i-1; j >= 0; j--) {
    //         auto& shape2 = shapes[j];
    //         if(!shape2.m_useless || !shape1.contains(shape2, m_map)) continue;
    //         shape1.m_useless = true;
    //     }
    // }

    // std::erase_if(shapes, [](const ShapeNew& shape){ return shape.m_useless; });
}