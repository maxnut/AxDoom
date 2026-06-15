#include "mesher.hpp"
#include "ankerl/unordered_dense.h"
#include "doom/specials.hpp"
#include "glm/common.hpp"
#include "glm/geometric.hpp"
#include "glm/trigonometric.hpp"
#include "nvrhi/nvrhi.h"
#include "shaders.hpp"
#include "wad_manager.hpp"
#include "wad/types.hpp"
#include "engine/core/app.hpp"
#include "glm/ext/vector_float2.hpp"

#include <algorithm>
#include <cstdint>
#include <unordered_set>

struct SplitPrepare {
    struct Entry {
        Split::Entry toSplitEntry(DoomMesh* mesh) {
            auto& v = mesh->getVertices();
            return Split::Entry{{&v[m_vertices[0]], &v[m_vertices[1]], &v[m_vertices[2]], &v[m_vertices[3]]},
                                m_type,
                                m_texResY,
                                m_texOffY,
                                m_floorHeight,
                                m_ceilingHeight,
                                m_unpegged};
        }

        std::array<uint64_t, 4> m_vertices;
        WallType m_type;
        float m_texResY = 0;
        float m_texOffY = 0;
        const doom::Fixed* m_floorHeight = nullptr;
        const doom::Fixed* m_ceilingHeight = nullptr;
        bool m_unpegged = false;
    };
    ankerl::unordered_dense::map<std::shared_ptr<DoomMesh>, std::vector<Entry>> m_affected;
};

static ankerl::unordered_dense::map<std::string, std::string> s_skyFlatToTexture {
    {"F_SKY1", "SKY1"},
    {"F_SKY2", "SKY2"},
    {"F_SKY3", "SKY3"},
};

static std::unordered_set<int16_t> s_moving{
    133, 135, 137, 99,  134, 136, 195, 174, 210, 209, 7,   9,   14,  15,  18,  20,  21,  23,  29,  41,  71,
    49,  50,  55,  101, 102, 103, 111, 112, 113, 122, 127, 131, 133, 135, 137, 140, 158, 159, 160, 161, 162,
    163, 164, 165, 166, 167, 168, 175, 203, 204, 221, 229, 233, 237, 176, 177, 178, 179, 180, 181, 182, 183,
    184, 185, 186, 187, 188, 191, 196, 205, 206, 211, 222, 230, 234, 238, 258, 259, 42,  43,  45,  60,  61,
    62,  63,  64,  66,  67,  65,  68,  69,  70,  114, 115, 116, 123, 132, 99,  134, 136, 2,   3,   4,   5,
    6,   8,   10,  16,  19,  22,  25,  30,  36,  37,  38,  40,  44,  53,  54,  56,  57,  58,  59,  108, 109,
    110, 119, 121, 130, 141, 72,  73,  74,  75,  76,  77,  82,  83,  84,  86,  87,  88,  89,  90,  91,  92,
    93,  94,  95,  96,  98,  105, 106, 107, 120, 128, 129, 142, 143, 144, 145, 146, 199, 200, 219, 227, 231,
    235, 147, 148, 149, 150, 151, 152, 256, 257, 155, 201, 202, 212, 220, 228, 232, 236, 24,  46,  47};

static std::unordered_set<int16_t> s_manualDoors{1, 26, 27, 28, 31, 32, 33, 34, 117, 118};

Mesher::Mesher(const wad::Map& map, const doom::Map& dmap, Buffer sectorBuffer)
    : m_map(map)
    , m_dmap(dmap)
    , m_sectorBuffer(sectorBuffer) {
    auto assetManager = App::get()->getAssetManager();
    m_vs = Shaders::getBaseVertexShader();
    m_ps = Shaders::getBasePixelShader();
    m_skyVs = Shaders::getSkyVertexShader();
    m_skyPs = Shaders::getSkyPixelShader();

    ankerl::unordered_dense::map<int16_t, std::vector<uint32_t>> tags;

    for (uint32_t i = 0; i < map.getSectors().size(); i++) {
        tags[map.getSectors()[i].m_tag].push_back(i);
    }

    for (auto& line : map.getLinedefs()) {
        if (line.m_type == 0)
            continue;
        bool isGenDoor = !((int)line.m_type < doom::GenLockedBase || (int)line.m_type >= doom::GenCeilingBase);
        if (s_moving.contains(line.m_type) || (line.m_type >= doom::GenCrusherBase) ||
            (isGenDoor && line.m_sectorTag != 0)) {
            if (!tags.contains(line.m_sectorTag))
                continue;
            for (auto& sec : tags.at(line.m_sectorTag))
                m_movingSectors.insert(sec);
        } else if (line.m_backSidedef != 0xFFFF && (s_manualDoors.contains(line.m_type) || isGenDoor)) {
            m_movingSectors.insert(map.getSidedefs().at(line.m_backSidedef).m_sectorNumber);
        }
    }
}

bool pointInsideAABB(const glm::vec4& aabb, const glm::vec2& point) {
    return point.x >= aabb.x && point.x <= aabb.z && point.y >= aabb.y && point.y <= aabb.w;
}

OptimizedWalls Mesher::generateWalls() {
    std::vector<WallResult> meshes;

    for (const wad::Linedef& linedef : m_map.getLinedefs()) {
        auto vec = wallsFromLinedef(linedef);

        for (const auto& mesh : vec)
            meshes.push_back(mesh);
    }

    return optimizeWalls(meshes);
}

WallResult Mesher::wallFromHeight(float floorHeight,
                                  float ceilingHeight,
                                  const wad::Vertex& start,
                                  const wad::Vertex& end,
                                  glm::vec2 texRes,
                                  glm::vec2 texOff,
                                  bool unpegged,
                                  WallType type,
                                  size_t sectorIdx,
                                  bool inverted) {
    std::shared_ptr<DoomMesh> mesh = std::make_shared<DoomMesh>(DoomMesh::Kind::Wall);

    std::array<glm::vec2, 4> uvs;

    if (type == WallType::MIDDLE_FLOATING) {
        if (!unpegged)
            floorHeight = ceilingHeight - texRes.y;
        else
            ceilingHeight = floorHeight + texRes.y;

        floorHeight += texOff.y;
        ceilingHeight += texOff.y;
    }

    float len =
        glm::distance(glm::vec2(start.m_xPosition, start.m_yPosition), glm::vec2(end.m_xPosition, end.m_yPosition));
    float height = std::max(ceilingHeight - floorHeight, 0.f);

    if (height == 0) {
        ceilingHeight = floorHeight;
    }

    float u = len / texRes.x;
    float v = height / texRes.y;
    float ox = texOff.x / texRes.x;
    float oy = texOff.y / texRes.y;

    if (unpegged && type == WallType::LOWER) {
        float sheight = ceilingHeight - floorHeight;
        float sv = sheight / texRes.y;

        uvs[3] = {ox, 1.f - sv + v};
        uvs[0] = {ox, 1.f - sv};
        uvs[2] = {u + ox, 1.f - sv + v};
        uvs[1] = {u + ox, 1.f - sv};
    } else if ((!unpegged && type == WallType::UPPER) ||
               (unpegged && (type == WallType::MIDDLE || type == WallType::MIDDLE_FLOATING))) {
        uvs[3] = {ox, v + oy};
        uvs[0] = {ox, oy};
        uvs[2] = {u + ox, v + oy};
        uvs[1] = {u + ox, oy};
    } else if (type == WallType::MIDDLE_FLOATING) {
        // offset is applied on vertices. dont shift uvs
        uvs[3] = {ox, 1.f};
        uvs[0] = {ox, 1.f - v};
        uvs[2] = {u + ox, 1.f};
        uvs[1] = {u + ox, 1.f - v};
    } else {
        uvs[3] = {ox, 1.f + oy};
        uvs[0] = {ox, 1.f - v + oy};
        uvs[2] = {u + ox, 1.f + oy};
        uvs[1] = {u + ox, 1.f - v + oy};
    }

    mesh->addVertex(DoomVertex({start.m_xPosition, floorHeight, start.m_yPosition}, uvs[0], sectorIdx));
    mesh->addVertex(DoomVertex({end.m_xPosition, floorHeight, end.m_yPosition}, uvs[1], sectorIdx));
    mesh->addVertex(DoomVertex({end.m_xPosition, ceilingHeight, end.m_yPosition}, uvs[2], sectorIdx));
    mesh->addVertex(DoomVertex({start.m_xPosition, ceilingHeight, start.m_yPosition}, uvs[3], sectorIdx));

    mesh->addIndex(2);
    mesh->addIndex(1);
    mesh->addIndex(0);
    mesh->addIndex(0);
    mesh->addIndex(3);
    mesh->addIndex(2);

    WallResult res{mesh};
    res.m_texOffY = texOff.y;
    res.m_texResY = texRes.y;
    res.m_unpegged = unpegged;
    res.m_wallType = type;
    res.m_inverted = inverted;
    return res;
}

void Mesher::assignMaterial(WallResult& res, std::shared_ptr<Texture> tex, bool sky) {
    if(sky) {
        res.m_mesh->m_kind = DoomMesh::Kind::SkyWall;
    }
    if (m_cachedMaterials.contains(tex.get())) {
        res.m_material = m_cachedMaterials[tex.get()];
        return;
    }

    std::shared_ptr<Material> material = std::make_shared<Material>(sky ? m_skyVs : m_vs, sky ? m_skyPs : m_ps);
    material->setTexture("g_texture", tex);
    material->setTexture("g_palettes", WadManager::get()->getPalettesTexture());
    material->setTexture("g_colormaps", WadManager::get()->getColormapTexture());
    material->replaceStructuredBuffer("g_sectorBuf", m_sectorBuffer, m_dmap.m_sectors.size());
    res.m_material = material;

    m_cachedMaterials[tex.get()] = material;
}

void Mesher::assignMaterial(GroundResult& res, std::shared_ptr<Texture> tex, bool sky) {
    if (m_cachedMaterials.contains(tex.get())) {
        res.m_material = m_cachedMaterials[tex.get()];
        return;
    }

    std::shared_ptr<Material> material = std::make_shared<Material>(sky ? m_skyVs : m_vs, sky ? m_skyPs : m_ps);
    material->setTexture("g_texture", tex);
    material->setTexture("g_palettes", WadManager::get()->getPalettesTexture());
    material->setTexture("g_colormaps", WadManager::get()->getColormapTexture());
    material->replaceStructuredBuffer("g_sectorBuf", m_sectorBuffer, m_dmap.m_sectors.size());
    res.m_material = material;

    m_cachedMaterials[tex.get()] = material;
}

std::vector<WallResult> Mesher::wallsFromLinedef(const wad::Linedef& linedef) {
    WadManager* manager = WadManager::get();

    const wad::Vertex& start = m_map.getVertices().at(linedef.m_startVertex);
    const wad::Vertex& end = m_map.getVertices().at(linedef.m_endVertex);

    const wad::Sidedef* frontSide = nullptr;
    const wad::Sidedef* backSide = nullptr;
    const wad::Sector* frontSector = nullptr;
    const doom::Sector* dFrontSector = nullptr;
    const wad::Sector* backSector = nullptr;
    const doom::Sector* dBackSector = nullptr;

    if (linedef.m_frontSidedef != 0xFFFF) {
        frontSide = &m_map.getSidedefs().at(linedef.m_frontSidedef);
        frontSector = &m_map.getSectors().at(frontSide->m_sectorNumber);
        dFrontSector = &m_dmap.m_sectors.at(frontSide->m_sectorNumber);
    }
    if (linedef.m_backSidedef != 0xFFFF) {
        backSide = &m_map.getSidedefs().at(linedef.m_backSidedef);
        backSector = &m_map.getSectors().at(backSide->m_sectorNumber);
        dBackSector = &m_dmap.m_sectors.at(backSide->m_sectorNumber);
    }

    const bool upperUnpegged = linedef.m_flags & 0x0008;
    const bool lowerUnpegged = linedef.m_flags & 0x0010;

    if (!frontSide)
        return {};

    if (!backSide) {
        if (frontSide->m_middleTextureName != "-") {
            std::shared_ptr<Texture> tex = manager->getTexture(frontSide->m_middleTextureName).m_texture;
            glm::vec2 texOffset = {frontSide->m_xOffset, frontSide->m_yOffset};

            WallResult mesh = wallFromHeight(frontSector->m_floorHeight,
                                             frontSector->m_ceilingHeight,
                                             start,
                                             end,
                                             {tex->getWidth(), tex->getHeight()},
                                             texOffset,
                                             upperUnpegged,
                                             WallType::MIDDLE,
                                             frontSide->m_sectorNumber,
                                             false);
            mesh.m_frontSector = frontSector ? frontSide->m_sectorNumber : -1;
            mesh.m_backSector = backSector ? backSide->m_sectorNumber : -1;
            mesh.m_floorHeight = &dFrontSector->floorheight;
            mesh.m_ceilingHeight = &dFrontSector->ceilingheight;

            mesh.m_floorSector = frontSector ? frontSide->m_sectorNumber : -1;
            mesh.m_ceilingSector = frontSector ? frontSide->m_sectorNumber : -1;

            assignMaterial(mesh, tex, false);

            return {mesh};
        }

        return {};
    }

    std::vector<WallResult> meshes;

    std::string texture = frontSide->m_upperTextureName;
    bool sky = false;
    bool invert = frontSector->m_ceilingHeight < backSector->m_ceilingHeight;
    if (!invert && backSector && s_skyFlatToTexture.contains(backSector->m_ceilingTextureName)) {
        texture = s_skyFlatToTexture[backSector->m_ceilingTextureName];
        sky = true;
    } else if(invert && frontSector && s_skyFlatToTexture.contains(frontSector->m_ceilingTextureName)) {
        texture = s_skyFlatToTexture[frontSector->m_ceilingTextureName];
        sky = true;
    }
    if (texture != "-") {
        std::shared_ptr<Texture> tex = manager->getTexture(texture).m_texture;
        glm::vec2 texOffset = {frontSide->m_xOffset, upperUnpegged ? frontSide->m_yOffset : -frontSide->m_yOffset};


        WallResult mesh = wallFromHeight(invert ? frontSector->m_ceilingHeight : backSector->m_ceilingHeight,
                                         invert ? backSector->m_ceilingHeight : frontSector->m_ceilingHeight,
                                         start,
                                         end,
                                         {tex->getWidth(), tex->getHeight()},
                                         texOffset,
                                         upperUnpegged,
                                         WallType::UPPER,
                                         frontSide->m_sectorNumber,
                                         invert);
        mesh.m_frontSector = frontSector ? frontSide->m_sectorNumber : -1;
        mesh.m_backSector = backSector ? backSide->m_sectorNumber : -1;
        mesh.m_floorHeight = &dBackSector->ceilingheight;
        mesh.m_ceilingHeight = &dFrontSector->ceilingheight;

        if (invert) {
            mesh.m_floorSector = frontSector ? frontSide->m_sectorNumber : -1;
            mesh.m_ceilingSector = backSector ? backSide->m_sectorNumber : -1;
        } else {
            mesh.m_floorSector = backSector ? backSide->m_sectorNumber : -1;
            mesh.m_ceilingSector = frontSector ? frontSide->m_sectorNumber : -1;
        }

        assignMaterial(mesh, tex, sky);

        meshes.push_back(mesh);
    }

    texture = backSide->m_upperTextureName;
    sky = false;
    invert = frontSector->m_ceilingHeight > backSector->m_ceilingHeight;
    if (!invert && frontSector && s_skyFlatToTexture.contains(frontSector->m_ceilingTextureName)) {
        texture = s_skyFlatToTexture[frontSector->m_ceilingTextureName];
        sky = true;
    } else if(invert && backSector && s_skyFlatToTexture.contains(backSector->m_ceilingTextureName)) {
        texture = s_skyFlatToTexture[backSector->m_ceilingTextureName];
        sky = true;
    }
    if (texture != "-") {
        std::shared_ptr<Texture> tex = manager->getTexture(texture).m_texture;
        glm::vec2 texOffset = {backSide->m_xOffset, upperUnpegged ? backSide->m_yOffset : -backSide->m_yOffset};

        WallResult mesh = wallFromHeight(invert ? backSector->m_ceilingHeight : frontSector->m_ceilingHeight,
                                         invert ? frontSector->m_ceilingHeight : backSector->m_ceilingHeight,
                                         end,
                                         start,
                                         {tex->getWidth(), tex->getHeight()},
                                         texOffset,
                                         upperUnpegged,
                                         WallType::UPPER,
                                         backSide->m_sectorNumber,
                                         invert);
        mesh.m_frontSector = frontSector ? frontSide->m_sectorNumber : -1;
        mesh.m_backSector = backSector ? backSide->m_sectorNumber : -1;
        mesh.m_floorHeight = &dFrontSector->ceilingheight;
        mesh.m_ceilingHeight = &dBackSector->ceilingheight;

        if (invert) {
            mesh.m_floorSector = backSector ? backSide->m_sectorNumber : -1;
            mesh.m_ceilingSector = frontSector ? frontSide->m_sectorNumber : -1;
        } else {
            mesh.m_floorSector = frontSector ? frontSide->m_sectorNumber : -1;
            mesh.m_ceilingSector = backSector ? backSide->m_sectorNumber : -1;
        }

        assignMaterial(mesh, tex, sky);

        meshes.push_back(mesh);
    }

    texture = frontSide->m_lowerTextureName;
    sky = false;
    invert = frontSector->m_floorHeight > backSector->m_floorHeight;
    if (!invert && backSector && s_skyFlatToTexture.contains(backSector->m_floorTextureName)) {
        texture = s_skyFlatToTexture[backSector->m_floorTextureName];
        sky = true;
    } else if(invert && frontSector && s_skyFlatToTexture.contains(frontSector->m_floorTextureName)) {
        texture = s_skyFlatToTexture[frontSector->m_floorTextureName];
        sky = true;
    }
    if (texture != "-") {
        std::shared_ptr<Texture> tex = manager->getTexture(texture).m_texture;
        glm::vec2 texOffset = {frontSide->m_xOffset, frontSide->m_yOffset};

        WallResult mesh = wallFromHeight(invert ? backSector->m_floorHeight : frontSector->m_floorHeight,
                                         invert ? frontSector->m_floorHeight : backSector->m_floorHeight,
                                         start,
                                         end,
                                         {tex->getWidth(), tex->getHeight()},
                                         texOffset,
                                         lowerUnpegged,
                                         WallType::LOWER,
                                         frontSide->m_sectorNumber,
                                         invert);
        mesh.m_frontSector = frontSector ? frontSide->m_sectorNumber : -1;
        mesh.m_backSector = backSector ? backSide->m_sectorNumber : -1;
        mesh.m_floorHeight = &dFrontSector->floorheight;
        mesh.m_ceilingHeight = &dBackSector->floorheight;

        if (invert) {
            mesh.m_floorSector = backSector ? backSide->m_sectorNumber : -1;
            mesh.m_ceilingSector = frontSector ? frontSide->m_sectorNumber : -1;
        } else {
            mesh.m_floorSector = frontSector ? frontSide->m_sectorNumber : -1;
            mesh.m_ceilingSector = backSector ? backSide->m_sectorNumber : -1;
        }

        assignMaterial(mesh, tex, sky);

        meshes.push_back(mesh);
    }

    texture = backSide->m_lowerTextureName;
    sky = false;
    invert = frontSector->m_floorHeight < backSector->m_floorHeight;
    if (!invert && frontSector && s_skyFlatToTexture.contains(frontSector->m_floorTextureName)) {
        texture = s_skyFlatToTexture[frontSector->m_floorTextureName];
        sky = true;
    } else if(invert && backSector && s_skyFlatToTexture.contains(backSector->m_floorTextureName)) {
        texture = s_skyFlatToTexture[backSector->m_floorTextureName];
        sky = true;
    }
    if (texture != "-") {
        std::shared_ptr<Texture> tex = manager->getTexture(texture).m_texture;
        glm::vec2 texOffset = {backSide->m_xOffset, backSide->m_yOffset}; //check this for bugs

        WallResult mesh = wallFromHeight(invert ? frontSector->m_floorHeight : backSector->m_floorHeight,
                                         invert ? backSector->m_floorHeight : frontSector->m_floorHeight,
                                         end,
                                         start,
                                         {tex->getWidth(), tex->getHeight()},
                                         texOffset,
                                         lowerUnpegged,
                                         WallType::LOWER,
                                         backSide->m_sectorNumber,
                                         invert);
        mesh.m_frontSector = frontSector ? frontSide->m_sectorNumber : -1;
        mesh.m_backSector = backSector ? backSide->m_sectorNumber : -1;
        mesh.m_floorHeight = &dBackSector->floorheight;
        mesh.m_ceilingHeight = &dFrontSector->floorheight;

        if (invert) {
            mesh.m_floorSector = frontSector ? frontSide->m_sectorNumber : -1;
            mesh.m_ceilingSector = backSector ? backSide->m_sectorNumber : -1;
        } else {
            mesh.m_floorSector = backSector ? backSide->m_sectorNumber : -1;
            mesh.m_ceilingSector = frontSector ? frontSide->m_sectorNumber : -1;
        }

        assignMaterial(mesh, tex, sky);

        meshes.push_back(mesh);
    }

    if (frontSide->m_middleTextureName != "-") {
        std::shared_ptr<Texture> tex = manager->getTexture(frontSide->m_middleTextureName).m_texture;
        glm::vec2 texOffset = {frontSide->m_xOffset, frontSide->m_yOffset};

        float floor = std::max(frontSector->m_floorHeight, backSector->m_floorHeight);
        float ceiling = std::min(frontSector->m_ceilingHeight, backSector->m_ceilingHeight);

        WallResult mesh = wallFromHeight(floor,
                                         ceiling,
                                         start,
                                         end,
                                         {tex->getWidth(), tex->getHeight()},
                                         texOffset,
                                         lowerUnpegged,
                                         WallType::MIDDLE_FLOATING,
                                         frontSide->m_sectorNumber,
                                         false);
        mesh.m_frontSector = frontSector ? frontSide->m_sectorNumber : -1;
        mesh.m_backSector = backSector ? backSide->m_sectorNumber : -1;

        mesh.m_floorSector = frontSide->m_sectorNumber;

        assignMaterial(mesh, tex, false);

        meshes.push_back(mesh);
    }

    if (backSide->m_middleTextureName != "-") {
        std::shared_ptr<Texture> tex = manager->getTexture(backSide->m_middleTextureName).m_texture;
        glm::vec2 texOffset = {backSide->m_xOffset, backSide->m_yOffset};

        float floor = std::max(frontSector->m_floorHeight, backSector->m_floorHeight);
        float ceiling = std::min(frontSector->m_ceilingHeight, backSector->m_ceilingHeight);

        WallResult mesh = wallFromHeight(floor,
                                         ceiling,
                                         end,
                                         start,
                                         {tex->getWidth(), tex->getHeight()},
                                         texOffset,
                                         lowerUnpegged,
                                         WallType::MIDDLE_FLOATING,
                                         backSide->m_sectorNumber,
                                         false);
        mesh.m_frontSector = frontSector ? frontSide->m_sectorNumber : -1;
        mesh.m_backSector = backSector ? backSide->m_sectorNumber : -1;

        mesh.m_floorSector = backSide->m_sectorNumber;

        assignMaterial(mesh, tex, false);

        meshes.push_back(mesh);
    }

    return meshes;
}

std::pair<GroundResult, GroundResult> Mesher::makeGroundResult(std::shared_ptr<DoomMesh> meshFloor, int sectorIdx) {
    GroundResult resultFloor;
    resultFloor.m_ceiling = false;
    GroundResult resultCeiling;
    resultCeiling.m_ceiling = true;

    resultFloor.m_mesh = meshFloor;
    auto meshCeiling = std::make_shared<DoomMesh>(DoomMesh::Kind::Ceiling);
    meshCeiling->setVertices(meshFloor->getVertices());
    meshCeiling->getIndices().insert(
        meshCeiling->getIndices().end(), meshFloor->getIndices().rbegin(), meshFloor->getIndices().rend());
    resultCeiling.m_mesh = meshCeiling;

    const wad::Sector& sector = m_map.getSectors()[sectorIdx];

    resultFloor.m_height = sector.m_floorHeight;
    resultCeiling.m_height = sector.m_ceilingHeight;

    if (sector.m_floorTextureName != "-") {
        std::string textureName = sector.m_floorTextureName;
        bool sky = s_skyFlatToTexture.contains(textureName);
        if (sky) {
            meshFloor->m_kind = DoomMesh::Kind::SkyFloor;
            textureName = s_skyFlatToTexture.at(textureName);
        }
        assignMaterial(resultFloor, WadManager::get()->getTexture(textureName).m_texture, sky);
    }

    if (sector.m_ceilingTextureName != "-") {
        std::string textureName = sector.m_ceilingTextureName;
        bool sky = s_skyFlatToTexture.contains(textureName);
        if (sky) {
            meshCeiling->m_kind = DoomMesh::Kind::SkyCeiling;
            textureName = s_skyFlatToTexture.at(textureName);
        }
        assignMaterial(resultCeiling, WadManager::get()->getTexture(textureName).m_texture, sky);
    }

    return {resultFloor, resultCeiling};
}

struct WallKey {
    bool operator==(const WallKey& other) const { return m_material == other.m_material; }

    Material* m_material = nullptr;
};

template <> struct std::hash<WallKey> {
    std::size_t operator()(WallKey const& s) const noexcept {
        size_t seed = 0;
        nvrhi::hash_combine(seed, s.m_material);
        return seed;
    }
};

OptimizedWalls Mesher::optimizeWalls(std::vector<WallResult> meshes) {
    OptimizedWalls out;

    ankerl::unordered_dense::map<WallKey, std::vector<WallResult>> materialMeshes;

    for (const auto& mesh : meshes) {
        bool bothSectorsAreStationary = true;
        WallKey key{mesh.m_material.get()};
        materialMeshes[key].push_back(mesh);
    }

    ankerl::unordered_dense::map<int64_t, SplitPrepare> splits;

    for (auto& pair : materialMeshes) {
        auto& vec = pair.second;
        if (vec.empty())
            continue;

        WallResult res;
        std::shared_ptr<DoomMesh> mesh = std::make_shared<DoomMesh>(vec.front().m_mesh->getKind());
        res.m_mesh = mesh;
        res.m_material = vec.front().m_material;

        for (const auto& oldMesh : vec) {
            for (uint32_t idx : oldMesh.m_mesh->getIndices()) {
                mesh->getIndices().push_back(idx + mesh->getVertices().size());
            }

            mesh->getVertices().insert(
                mesh->getVertices().end(), oldMesh.m_mesh->getVertices().begin(), oldMesh.m_mesh->getVertices().end());

            const auto v = mesh->getVertices().size();

            auto addToSector = [&](size_t sector) {
                SplitPrepare::Entry& entry = splits[sector].m_affected[mesh].emplace_back();
                entry.m_floorHeight = oldMesh.m_floorHeight;
                entry.m_ceilingHeight = oldMesh.m_ceilingHeight;
                entry.m_texOffY = oldMesh.m_texOffY;
                entry.m_texResY = oldMesh.m_texResY;
                entry.m_type = oldMesh.m_wallType;
                entry.m_unpegged = oldMesh.m_unpegged;
                entry.m_vertices = {v - 4, v - 3, v - 2, v - 1};
            };

            if (m_movingSectors.contains(oldMesh.m_floorSector)) {
                addToSector(oldMesh.m_floorSector);
            }
            if (oldMesh.m_ceilingSector != oldMesh.m_floorSector && m_movingSectors.contains(oldMesh.m_ceilingSector)) {
                addToSector(oldMesh.m_ceilingSector);
            }
        }

        mesh->build(true);

        out.m_walls.push_back(res);
    }

    auto transferSplits = [&](SplitPrepare& prepare, Split& split) {
        for (auto& affectedPair : prepare.m_affected) {
            split.m_affectedMeshes.push_back(affectedPair.first);
            for (auto& entry : affectedPair.second) {
                split.m_affectedLinedefs.push_back(entry.toSplitEntry(affectedPair.first.get()));
            }
        }
    };

    for (auto& splitPair : splits) {
        auto& split = out.m_splits[splitPair.first];
        transferSplits(splitPair.second, split);
    }

    return out;
}

struct GroundKey {
    bool operator==(const GroundKey& other) const {
        return m_material == other.m_material && m_ceiling == other.m_ceiling;
    }

    Material* m_material = nullptr;
    bool m_ceiling = false;
};

template <> struct std::hash<GroundKey> {
    std::size_t operator()(GroundKey const& s) const noexcept {
        size_t seed = 0;
        nvrhi::hash_combine(seed, s.m_material);
        nvrhi::hash_combine(seed, s.m_ceiling);
        return seed;
    }
};

//TODO: remove all shared vertices and retriangulate
std::vector<GroundResult> Mesher::optimizeGround(std::vector<GroundResult> results) {
    std::vector<GroundResult> out;

    ankerl::unordered_dense::map<GroundKey, std::vector<GroundResult>> groundMeshes;

    for (const auto& result : results) {
        GroundKey key{result.m_material.get(), result.m_ceiling};
        groundMeshes[key].push_back(result);
    }

    for (auto& pair : groundMeshes) {
        std::vector<GroundResult>& vec = pair.second;

        GroundResult result;

        std::shared_ptr<DoomMesh> mesh = std::make_shared<DoomMesh>(vec.at(0).m_mesh->getKind());
        ankerl::unordered_dense::set<uint32_t> sectorsContained;

        result.m_material = vec.at(0).m_material;
        result.m_height = vec.at(0).m_height;
        result.m_ceiling = vec.at(0).m_ceiling;

        for (const auto& oldGround : vec) {
            for (uint32_t idx : oldGround.m_mesh->getIndices()) {
                mesh->getIndices().push_back(idx + mesh->getVertices().size());
            }

            for (DoomVertex& vert : oldGround.m_mesh->getVertices()) {
                vert.m_position.y = oldGround.m_height;
                mesh->getVertices().push_back(vert);
                if (m_movingSectors.contains(vert.m_sectorIndex)) {
                    sectorsContained.insert(vert.m_sectorIndex);
                }
            }
        }

        mesh->build(true);
        mesh->m_sectors = std::move(sectorsContained.values());
        result.m_mesh = mesh;

        out.push_back(result);
    }

    return out;
}

Graph Mesher::buildGraph(int sectorIdx) {
    Graph graph;

    auto linedefs = getSectorLinedefsExcludeInner(sectorIdx);

    for (const wad::Linedef* line : linedefs) {
        graph.m_list.emplace_back();
        graph.m_list.emplace_back();
        HalfEdge& ha = graph.m_list[graph.m_list.size() - 2];
        ha.m_linedef = line;
        HalfEdge& hb = graph.m_list[graph.m_list.size() - 1];
        hb.m_linedef = line;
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

    for (auto& pair : graph.m_mapping) {
        std::sort(pair.second.begin(), pair.second.end(), [&](size_t first, size_t second) {
            return graph.m_list[first].m_angle < graph.m_list[second].m_angle;
        });
    }

    return graph;
}

std::vector<Shape> Mesher::detectShapes(int sectorIdx) {
    Graph graph = buildGraph(sectorIdx);

    for (auto& he : graph.m_list) {
        uint16_t vertex = he.m_to;
        auto& outgoing = graph.m_mapping[vertex];
        for (size_t i = 0; i < outgoing.size(); i++) {
            if (outgoing[i] != he.m_twin)
                continue;
            he.m_next = outgoing[(i + 1) % outgoing.size()];
            break;
        }
    }

    std::unordered_set<Shape> set;

    for (auto& he : graph.m_list) {
        if (he.m_visited)
            continue;
        Shape shape;
        HalfEdge* current = &he;
        do {
            current->m_visited = true;
            shape.m_vertices.push_back(current->m_from);
            current = &graph.m_list[current->m_next];
        } while (current != &he);

        shape.m_aabb = {std::numeric_limits<float>::max(),
                        std::numeric_limits<float>::max(),
                        -std::numeric_limits<float>::max(),
                        -std::numeric_limits<float>::max()};
        float area = 0.0f;

        for (size_t i = 0; i < shape.m_vertices.size(); ++i) {
            const wad::Vertex& a = m_map.getVertices()[shape.m_vertices[i]];

            const wad::Vertex& b = m_map.getVertices()[shape.m_vertices[(i + 1) % shape.m_vertices.size()]];

            area += (float)a.m_xPosition * (float)b.m_yPosition - (float)b.m_xPosition * (float)a.m_yPosition;

            shape.m_aabb.x = glm::min(shape.m_aabb.x, (float)a.m_xPosition);
            shape.m_aabb.y = glm::min(shape.m_aabb.y, (float)a.m_yPosition);

            shape.m_aabb.z = glm::max(shape.m_aabb.z, (float)a.m_xPosition);
            shape.m_aabb.w = glm::max(shape.m_aabb.w, (float)a.m_yPosition);
        }

        area *= 0.5f;
        shape.m_area = area;
        shape.m_sectorIdx = sectorIdx;

        set.insert(std::move(shape));
    }

    std::vector<Shape> faces;
    faces.reserve(set.size());
    for (auto it = set.begin(); it != set.end();) {
        faces.push_back(std::move(set.extract(it++).value()));
    }

    determineUselessShapes(faces, graph, sectorIdx);

    return faces;
}

std::vector<std::shared_ptr<ShapeTreeNode>> Mesher::buildTrees(std::vector<Shape>& shapes) {
    ankerl::unordered_dense::map<const Shape*, std::shared_ptr<ShapeTreeNode>> map;

    for (size_t i = 0; i < shapes.size(); i++) {
        const Shape* ptr = &shapes[i];
        auto tree = std::make_shared<ShapeTreeNode>(ptr);
        map[ptr] = tree;
    }

    std::sort(shapes.begin(), shapes.end(), [](auto& shape1, auto& shape2) {
        return std::abs(shape1.m_area) < std::abs(shape2.m_area);
    });

    for (size_t i = 1; i < shapes.size(); i++) {
        auto& shape1 = shapes[i];
        for (int64_t j = i - 1; j >= 0; j--) {
            auto& shape2 = shapes[j];
            auto nodeShape2 = map[&shape2];
            if (nodeShape2->m_parent)
                continue;
            if (!shape1.contains(shape2, m_map))
                continue;
            auto nodeShape1 = map[&shape1];

            nodeShape1->m_children.push_back(nodeShape2);
            nodeShape2->m_parent = nodeShape1.get();
        }
    }

    std::vector<std::shared_ptr<ShapeTreeNode>> roots;
    for (auto& pair : map) {
        if (pair.second->m_parent != nullptr)
            continue;
        roots.push_back(pair.second);
    }

    return roots;
}

std::vector<GroundResult> Mesher::generateGround() {
    std::vector<GroundResult> meshes;

    int size = m_map.getSectors().size();

    for (int secIdx = 0; secIdx < m_map.getSectors().size(); secIdx++) {
        std::vector<Shape> shapes = detectShapes(secIdx);
        auto trees = buildTrees(shapes);
        for (auto& tree : trees) {
            std::vector<std::pair<const Shape*, std::vector<const Shape*>>> pairs;
            buildShapesWithHoles(tree, pairs);
            for (auto& shapeWithHoles : pairs) {
                auto mesh = triangulateShape(shapeWithHoles.first, shapeWithHoles.second);
                if (!mesh) {
                    std::cout << "Failed to triangulate shape!" << std::endl;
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

void Mesher::buildShapesWithHoles(std::shared_ptr<ShapeTreeNode>& tree,
                                  std::vector<std::pair<const Shape*, std::vector<const Shape*>>>& res) {
    std::pair<const Shape*, std::vector<const Shape*>> pair;
    pair.first = tree->m_shape;

    for (auto& child : tree->m_children) {
        pair.second.push_back(child->m_shape);
        for (auto& child2 : child->m_children) {
            buildShapesWithHoles(child2, res);
        }
    }

    res.push_back(std::move(pair));
}

bool Shape::contains(const Shape& other, const wad::Map& map) const {
    if (std::abs(other.m_area) > std::abs(m_area))
        return false;

    if (!pointInsideAABB(m_aabb, {other.aabbLeft(), other.aabbBottom()}) ||
        !pointInsideAABB(m_aabb, {other.aabbLeft(), other.aabbTop()}) ||
        !pointInsideAABB(m_aabb, {other.aabbRight(), other.aabbBottom()}) ||
        !pointInsideAABB(m_aabb, {other.aabbRight(), other.aabbTop()})) {
        return false;
    }

    for (uint16_t vertex : other.m_vertices) {
        const wad::Vertex& vert = map.getVertices()[vertex];
        if (!containsPoint({vert.m_xPosition, vert.m_yPosition}, map))
            return false;
    }
    return true;
}

bool Shape::containsPoint(const glm::vec2& point, const wad::Map& map) const {
    constexpr float EPS = 1e-6f;

    auto pointOnSegment = [&](float px, float py, float x0, float y0, float x1, float y1) -> bool {
        float dx = x1 - x0;
        float dy = y1 - y0;

        float cross = (px - x0) * dy - (py - y0) * dx;
        if (std::abs(cross) > EPS)
            return false;

        float dot = (px - x0) * (px - x1) + (py - y0) * (py - y1);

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

        
        bool intersects = ((y0 > py) != (y1 > py)) && (px < (x1 - x0) * (py - y0) / (y1 - y0) + x0);

        if (intersects)
            inside = !inside;
    }

    return inside;
}

std::vector<DoomVertex> Shape::getVertices(const wad::Map& map) const {
    std::vector<DoomVertex> ret;
    for (uint16_t vertex : m_vertices) {
        auto& vert = map.getVertices()[vertex];
        ret.emplace_back(DoomVertex{{vert.m_xPosition, 0, vert.m_yPosition}, {}, m_sectorIdx});
    }
    return ret;
}

std::vector<const wad::Linedef*> Mesher::getSectorLinedefsExcludeInner(int sectorIdx) {
    std::vector<const wad::Linedef*> linedefs;

    for (const wad::Linedef& linedef : m_map.getLinedefs()) {
        if (isLinedefInSectorExcludeInner(linedef, sectorIdx))
            linedefs.push_back(&linedef);
    }

    return linedefs;
}

bool Mesher::isLinedefInSectorExcludeInner(const wad::Linedef& linedef, int sectorIdx) {
    if (linedef.m_frontSidedef != 0xFFFF) {
        const wad::Sidedef& front = m_map.getSidedefs()[linedef.m_frontSidedef];
        if (front.m_sectorNumber == sectorIdx) {
            if (linedef.m_backSidedef == 0xFFFF)
                return true;
            const wad::Sidedef& back = m_map.getSidedefs()[linedef.m_backSidedef];
            if (back.m_sectorNumber == sectorIdx)
                return false; // don't return lines that have both sides as the sector. basically they're useless linedefs
            return true;
        }
    }
    if (linedef.m_backSidedef == 0xFFFF)
        return false;

    const wad::Sidedef& back = m_map.getSidedefs()[linedef.m_backSidedef];

    if (back.m_sectorNumber == sectorIdx)
        return true;
    return false;
}

std::shared_ptr<DoomMesh> Mesher::triangulateShape(const Shape* shape, const std::vector<const Shape*>& holes) {
    std::vector<std::vector<DoomVertex>> polygon;

    polygon.push_back(shape->getVertices(m_map));

    for (auto& hole : holes) {
        polygon.push_back(hole->getVertices(m_map));
    }

    std::vector<uint32_t> indices = mapbox::earcut<uint32_t>(polygon);
    if (indices.empty())
        return nullptr;
    std::reverse(indices.begin(), indices.end());

    std::shared_ptr<DoomMesh> mesh = std::make_shared<DoomMesh>(DoomMesh::Kind::Floor);
    mesh->setIndices(std::move(indices));

    for (auto& poly : polygon) {
        mesh->getVertices().insert(mesh->getVertices().end(), poly.begin(), poly.end());
    }

    for (DoomVertex& vert : mesh->getVertices())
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
    std::sort(shapes.begin(), shapes.end(), [](auto& shape1, auto& shape2) {
        return std::abs(shape1.m_area) < std::abs(shape2.m_area);
    });

    for (auto& shape : shapes) {
        if (shape.m_vertices.size() < 3) {
            shape.m_kind = Shape::Kind::Useless;
            std::cout << std::format("Shape has less than 3 vertices! Sector: {}\n", sectorIdx);
            for (uint16_t vertex : shape.m_vertices) {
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
        for (size_t idx : graph.m_mapping.at(from)) {
            const HalfEdge& edge = graph.m_list[idx];
            if (edge.m_to != to)
                continue;
            culprit = edge.m_linedef;
            break;
        }
        assert(culprit);
        bool sameDirection = from == culprit->m_startVertex;
        bool ccw = shape.m_area > 0;

        uint16_t interior = 0;
        if (ccw) {
            interior = sameDirection ? culprit->m_backSidedef : culprit->m_frontSidedef;
        } else {
            interior = sameDirection ? culprit->m_frontSidedef : culprit->m_backSidedef;
        }

        if (interior == 0xFFFF || m_map.getSidedefs()[interior].m_sectorNumber != sectorIdx) {
            shape.m_kind = Shape::Kind::Hole;
        }

        // if(interior != 0xFFFF && m_map.m_sidedefs[interior].m_sectorNumber == sectorIdx) {
        //     allUseless = false;
        //     break;
        // }
        // }
        // if(allUseless) shape.m_kind = Shape::Kind::Hole;
    }

    for (size_t i = 1; i < shapes.size(); i++) {
        auto& shape1 = shapes[i];
        if (shape1.m_kind != Shape::Kind::Shape)
            continue;
        for (int64_t j = i - 1; j >= 0; j--) {
            auto& shape2 = shapes[j];
            if (shape2.m_kind != Shape::Kind::Shape || !shape1.sharesAnyVertices(shape2))
                continue;
            shape2.m_kind = Shape::Kind::Useless;
        }
    }

    std::erase_if(shapes, [](const Shape& shape) { return shape.m_kind == Shape::Kind::Useless; });
}