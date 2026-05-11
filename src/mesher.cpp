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

Mesher::Mesher(const wad::Map& map) : m_map(map) {
    auto assetManager = App::get()->getAssetManager();
    m_vs = assetManager->getShader("shader.hlsl", "VSMain", ShaderType::Vertex, ShaderLanguage::HLSL);
    m_ps = assetManager->getShader("shader.hlsl", "PSMain", ShaderType::Pixel, ShaderLanguage::HLSL);
}

bool pointInsideAABB(glm::vec2 min, glm::vec2 max, const wad::Vertex& point) {
    return point.m_xPosition > min.x
        && point.m_xPosition < max.x
        && point.m_yPosition > min.y
        && point.m_yPosition < max.y;
}

bool Mesher::isPointInPolygon(const Shape& poly, const wad::Vertex& point) {
    const auto& verts = m_map.m_vertices;
    int crossings = 0;

    for (const auto& line : poly.m_linedefs) {
        const wad::Vertex& v0 = verts[line.m_startVertex];
        const wad::Vertex& v1 = verts[line.m_endVertex];

        float x0 = v0.m_xPosition, y0 = v0.m_yPosition;
        float x1 = v1.m_xPosition, y1 = v1.m_yPosition;
        float px = point.m_xPosition, py = point.m_yPosition;

        // Check if the ray crosses this edge
        bool cond1 = (y0 > py) != (y1 > py); // y between edge y-range
        if (cond1) {
            float atX = (x1 - x0) * (py - y0) / (y1 - y0 + 1e-9f) + x0; // avoid div by 0
            if (px < atX) {
                ++crossings;
            }
        }
    }

    return (crossings % 2) == 1;
}

bool Mesher::isShapeInside(const Shape& A, const Shape& B, const glm::vec4& aabb) {
    wad::Vertex center;
    std::unordered_set<int> uniqueVertices;
    for (const wad::Linedef& v : B.m_linedefs) {
        uniqueVertices.insert(v.m_startVertex);
        uniqueVertices.insert(v.m_endVertex);
    }
    double xSum = 0.0;
    double ySum = 0.0;

    for (int index : uniqueVertices) {
        xSum += m_map.m_vertices[index].m_xPosition;
        ySum += m_map.m_vertices[index].m_yPosition;
    }
    xSum /= uniqueVertices.size();
    ySum /= uniqueVertices.size();

    center.m_xPosition = (int16_t)xSum;
    center.m_yPosition = (int16_t)ySum;
    if(!pointInsideAABB({aabb.x, aabb.y}, {aabb.z, aabb.w}, center))
        return false;

    return isPointInPolygon(A, center);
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

std::vector<GroundResult> Mesher::generateGround() {
    std::vector<GroundResult> meshes;

    int size = m_map.m_sectors.size();

    // for(int secIdx = 0; secIdx < size; secIdx++) {
    //     subdivideSector(secIdx);
    // }

    for(int secIdx = 0; secIdx < m_map.m_sectors.size(); secIdx++) {

        auto shapes = detectShapes(secIdx);

        auto shapesNew = detectShapesNew(secIdx);

        if(shapes.size() == 0)
            continue;

        std::vector<std::vector<Vertex>> holes;

        for(const auto& shape : shapes) {
            std::vector<Vertex> vertices = getLindefesAsVertices(shape.m_linedefs);
            holes.push_back(vertices);
        }

        std::vector<uint32_t> removeFromHoles;

        int biggestShapeIndex;
        glm::vec4 biggestShape = determineBiggestShape(biggestShapeIndex, shapes);

        for(int i = 0; i < shapes.size(); i++) {
            if(i == biggestShapeIndex)
                continue;

            if(isShapeInside(shapes[biggestShapeIndex], shapes[i], biggestShape))
                continue;

            std::vector<Vertex> floorVertices = holes.at(i);
            removeFromHoles.push_back(i);

            if(floorVertices.size() < 3) continue;

            auto pair = makeGroundResult(triangulatePolygon(floorVertices), secIdx);
            meshes.push_back(pair.first);
            meshes.push_back(pair.second);
        }

        std::vector<Vertex> floorVertices = holes.at(biggestShapeIndex);
        removeFromHoles.push_back(biggestShapeIndex);

        for(int i : removeFromHoles)
            holes[i].clear();

        holes.erase(holes.begin() + biggestShapeIndex);

        if(holes.size() > 0) {
            auto mesh = triangulatePolygon(floorVertices, holes);
            if(mesh) {
                auto pair = makeGroundResult(mesh, secIdx);
                meshes.push_back(pair.first);
                meshes.push_back(pair.second);
            }
        }
        else {
            auto mesh = triangulatePolygon(floorVertices);
            if(mesh) {
                auto pair = makeGroundResult(mesh, secIdx);
                meshes.push_back(pair.first);
                meshes.push_back(pair.second);
            }
        }
    }

    return optimizeGround(meshes);
    //return meshes;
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

std::vector<Shape> Mesher::detectShapes(int sectorIdx) {
    std::vector<Shape> shapes;
    std::unordered_set<const wad::Linedef*> analyzedLinedefs;

    size_t orderCount = 0;

    const wad::Linedef* currentLinedef = nullptr;
    int16_t currentVertexIdx = -1;

    std::vector<const wad::Linedef*> sectorLinedefs = getSectorLinedefs(sectorIdx);

    while(orderCount < sectorLinedefs.size()) {
        bool hasBeenAnalyzed = true;

        for(const wad::Linedef* linedef : sectorLinedefs) {
            if(linedef->m_frontSidedef != 0xFFFF && linedef->m_backSidedef != 0xFFFF
                && m_map.m_sidedefs[linedef->m_frontSidedef].m_sectorNumber == m_map.m_sidedefs[linedef->m_backSidedef].m_sectorNumber) {
                continue;
            }
            if(!analyzedLinedefs.contains(linedef)) {
                currentLinedef = linedef;
                hasBeenAnalyzed = false;
                break;
            }
        }

        if(hasBeenAnalyzed) break;

        Shape shape;
        std::unordered_set<const wad::Linedef*> shapeLinedefContains;

        currentVertexIdx = currentLinedef->m_endVertex;

        while(true) {
            shapeLinedefContains.insert(currentLinedef);
            shape.m_linedefs.push_back(*currentLinedef);
            analyzedLinedefs.insert(currentLinedef);

            size_t previousOrderCount = orderCount;

            for(const wad::Linedef* linedef : sectorLinedefs) {
                if(shapeLinedefContains.contains(linedef))
                    continue;

                if(linedef->m_frontSidedef != 0xFFFF && linedef->m_backSidedef != 0xFFFF
                    && m_map.m_sidedefs[linedef->m_frontSidedef].m_sectorNumber == m_map.m_sidedefs[linedef->m_backSidedef].m_sectorNumber) {
                    continue;
                }

                if(linedef->m_startVertex == currentVertexIdx || linedef->m_endVertex == currentVertexIdx) {
                    currentLinedef = linedef;
                    currentVertexIdx = (linedef->m_startVertex == currentVertexIdx) ? linedef->m_endVertex : linedef->m_startVertex;
                    orderCount++;
                    break;
                }
            }

            if(previousOrderCount == orderCount) break;
        }

        if(shape.m_linedefs.size() < 3) {
            std::cout << "Shape has less than 3 lines: " << shape.m_linedefs.size() << "\n";
        }

        shapes.push_back(shape);
    }

    return shapes;
}

std::vector<const wad::Linedef*> Mesher::getSectorLinedefs(int sectorIdx) {
    std::vector<const wad::Linedef*> linedefs;

    for(const wad::Linedef& linedef : m_map.m_linedefs) {
        if(isLinedefInSector(linedef, sectorIdx))
            linedefs.push_back(&linedef);
    }

    return linedefs;
}

bool Mesher::isLinedefInSector(const wad::Linedef& linedef, int sectorIdx) {
    if(linedef.m_frontSidedef != 0xFFFF) {
        const wad::Sidedef& front = m_map.m_sidedefs[linedef.m_frontSidedef];
        if(front.m_sectorNumber == sectorIdx) return true;
    }
    if(linedef.m_backSidedef == 0xFFFF) return false;

    const wad::Sidedef& back = m_map.m_sidedefs[linedef.m_backSidedef];

    if(back.m_sectorNumber == sectorIdx) return true;
    return false;
}

glm::vec4 Mesher::determineBiggestShape(int& outBiggestIndex, std::vector<Shape>& shapes) {
    float biggestArea = -std::numeric_limits<float>::max();
    int biggestAABBIndex = 0;

    glm::vec2 aabbMin = {std::numeric_limits<float>::max(), std::numeric_limits<float>::max()};
    glm::vec2 aabbMax = {-std::numeric_limits<float>::max(), -std::numeric_limits<float>::max()};

    for(int i = 0; i < shapes.size(); i++) {
        const auto& shape = shapes[i];

        glm::vec2 vtxMin = {std::numeric_limits<float>::max(), std::numeric_limits<float>::max()};
        glm::vec2 vtxMax = {-std::numeric_limits<float>::max(), -std::numeric_limits<float>::max()};

        for(const wad::Linedef& linedef : shape.m_linedefs) {
            const wad::Vertex& start = m_map.m_vertices[linedef.m_startVertex];
            const wad::Vertex& end = m_map.m_vertices[linedef.m_endVertex];

            vtxMin = glm::min(vtxMin, glm::vec2(start.m_xPosition, start.m_yPosition));
            vtxMax = glm::max(vtxMax, glm::vec2(end.m_xPosition, end.m_yPosition));
        }

        float area = (vtxMax.x - vtxMin.x) * (vtxMax.y - vtxMin.y);

        if(area > biggestArea) {
            biggestArea = area;
            biggestAABBIndex = i;
            aabbMin = vtxMin;
            aabbMax = vtxMax;
        }
    }

    outBiggestIndex = biggestAABBIndex;
    return glm::vec4(aabbMin.x, aabbMin.y, aabbMax.x, aabbMax.y);
}


std::vector<Vertex> Mesher::getLindefesAsVertices(std::vector<wad::Linedef> linedefs) {
    std::unordered_set<Vertex> verticesContains;
    std::vector<Vertex> vertices;

    for(const wad::Linedef& linedef : linedefs) {
        const wad::Vertex& start = m_map.m_vertices[linedef.m_startVertex];
        const wad::Vertex& end = m_map.m_vertices[linedef.m_endVertex];

        Vertex v1({start.m_xPosition, 0, start.m_yPosition}, {0, 0});
        Vertex v2({end.m_xPosition, 0, end.m_yPosition}, {0, 0});

        if(!verticesContains.contains(v1)) { vertices.push_back(v1); verticesContains.insert(v1); }
        if(!verticesContains.contains(v2)) { vertices.push_back(v2); verticesContains.insert(v2); }
    }

    return vertices;
}

std::shared_ptr<Mesh> Mesher::triangulatePolygon(std::vector<Vertex>& body, std::vector<std::vector<Vertex>>& holes) {
    std::vector<std::vector<Vertex>> polygon;

    polygon.push_back(body);

    for(auto& hole : holes) {
        if(hole.size() == 0) continue;

        polygon.push_back(hole);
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

std::shared_ptr<Mesh> Mesher::triangulatePolygon(std::vector<Vertex>& body) {
    std::vector<std::vector<Vertex>> polygon;

    polygon.push_back(body);

    std::vector<uint32_t> indices = mapbox::earcut<uint32_t>(polygon);
    if(indices.empty()) return nullptr;
    std::reverse(indices.begin(), indices.end());
    std::shared_ptr<Mesh> mesh = std::make_shared<Mesh>();
    mesh->setIndices(indices);
    mesh->setVertices(polygon[0]);

    for(Vertex& vert : mesh->getVertices())
        vert.m_texCoord = {vert.m_position.x / 64.f, vert.m_position.z / 64.f};

    mesh->build(App::get()->getDeviceManager(), true);

    return mesh;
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

glm::vec4 Mesher::shapeAABB(const Shape& shape) {

    glm::vec2 aabbMin = {std::numeric_limits<float>::max(), std::numeric_limits<float>::max()};
    glm::vec2 aabbMax = {-std::numeric_limits<float>::max(), -std::numeric_limits<float>::max()};

    for(const wad::Linedef& linedef : shape.m_linedefs) {
        const wad::Vertex& start = m_map.m_vertices[linedef.m_startVertex];
        const wad::Vertex& end = m_map.m_vertices[linedef.m_endVertex];

        aabbMin.x = glm::min(aabbMin.x, (float)glm::min(start.m_xPosition, end.m_xPosition));
        aabbMin.y = glm::min(aabbMin.y, (float)glm::min(start.m_yPosition, end.m_yPosition));

        aabbMax.x = glm::max(aabbMax.x, (float)glm::max(start.m_xPosition, end.m_xPosition));
        aabbMax.y = glm::max(aabbMax.y, (float)glm::max(start.m_yPosition, end.m_yPosition));
    }

    return {aabbMin.x, aabbMin.y, aabbMax.x, aabbMax.y};
}

// void Mesher::subdivideSector(int sectorID) {

//     struct Parent {
//         Shape* self;
//         std::vector<Shape*> children;
//     };

//     std::vector<Parent> parents;

//     auto shapes = detectShapes(sectorID);
//     for(auto& shape : shapes) {
//         Parent p;
//         p.self = &shape;
//         parents.push_back(p);
//     }

//     for(auto& parent : parents) {
//         auto aabb = shapeAABB(*parent.self);

//         for(auto& shape : shapes) {
//             if(&shape == parent.self) continue;

//             bool inside = isShapeInside(*parent.self, shape, aabb);
//             for(wad::Linedef& linedef : shape.m_linedefs) {
//                 const wad::Vertex& start = m_map.m_vertices[linedef.m_startVertex];
//                 const wad::Vertex& end = m_map.m_vertices[linedef.m_endVertex];

//                 if(inside) {
//                     parent.children.push_back(&shape);
//                     break;
//                 }
//             }
//         }
//     }

//     parents.erase(std::remove_if(
//     parents.begin(), parents.end(),
//     [](const Parent& x) { 
//         return x.children.size() == 0;
//     }), parents.end());

//     std::function<void(Shape*, int)> replace = [&](Shape* shape, int sector) {
//         for(auto& line : shape->m_linedefs) {
//             if(m_map.m_sidedefs[line.m_frontSidedef].m_sectorNumber == sectorID) {
//                 m_map.m_sidedefs[line.m_frontSidedef].m_sectorNumber = sector;
//             }

//             if(line.m_backSidedef != 0xFFFF && m_map.m_sidedefs[line.m_backSidedef].m_sectorNumber == sectorID) {
//                 m_map.m_sidedefs[line.m_backSidedef].m_sectorNumber = sector;
//             }
//         }
//     };

//     for(auto& parent : parents) {
//         wad::Sector& s = m_map.m_sectors[sectorID];
//         m_map.m_sectors.push_back(s);

//         replace(parent.self, m_map.m_sectors.size() - 1);
        
//         for(auto& child : parent.children) {
//             replace(child, m_map.m_sectors.size() - 1);
//         }
//     }
// }


Mesher::Graph Mesher::buildGraph(int sectorIdx) {
    Graph graph;

    auto linedefs = getSectorLinedefs(sectorIdx);

    for(const wad::Linedef* line : linedefs) {
        graph[line->m_startVertex].push_back(line->m_endVertex);
        graph[line->m_endVertex].push_back(line->m_startVertex);
    }

    return graph;
}

std::vector<ShapeNew> Mesher::detectShapesNew(int sectorIdx) {
    Graph graph = buildGraph(sectorIdx);
    std::unordered_set<uint16_t> vertexSet;
    for(auto& pair : graph) vertexSet.insert(pair.first);

    std::unordered_set<ShapeNew> set;
    while(!vertexSet.empty()) {
        auto it = vertexSet.begin();
        uint16_t polled = *it;
        vertexSet.erase(it);
        std::vector<ShapeNew> detected;
        std::unordered_set<uint16_t> visited;
        detectShapesRecursive(graph, detected, visited, polled, 0xFFFF);
        for(auto& shape : detected) {
            std::sort(shape.m_vertices.begin(), shape.m_vertices.end());
            set.insert(shape);
            for(uint16_t vertex : shape.m_vertices) vertexSet.erase(vertex);
        }
    }
    std::vector<ShapeNew> ret;
    ret.reserve(set.size());
    for (auto it = set.begin(); it != set.end(); ) {
        ret.push_back(std::move(set.extract(it++).value()));
    }
    return ret;
}

uint16_t Mesher::detectShapesRecursive(const Graph& graph, std::vector<ShapeNew>& shapes, std::unordered_set<uint16_t> visited, uint16_t current, uint16_t previous) {
    if(visited.contains(current)) {
        shapes.emplace_back();
        return current; // enter walkback mode
    }
    visited.insert(current);

    uint16_t walkback = 0xFFFF;

    auto& connections = graph.at(current);
    for(uint16_t connection : connections) {
        if(connection == previous) continue;

        walkback = detectShapesRecursive(graph, shapes, visited, connection, current);

        if(walkback != 0xFFFF) {
            shapes.back().m_vertices.push_back(current);
            if(current != walkback) break;
        }
    }

    visited.erase(current);
    return walkback;
}