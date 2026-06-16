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

static ankerl::unordered_dense::map<std::string, std::string> s_skyFlatToTexture{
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

Mesher::Mesher(const doom::Map& map, Buffer sectorBuffer)
    : m_map(map)
    , m_sectorBuffer(sectorBuffer) {
    auto assetManager = App::get()->getAssetManager();
    m_vs = Shaders::getBaseVertexShader();
    m_ps = Shaders::getBasePixelShader();
    m_skyVs = Shaders::getSkyVertexShader();
    m_skyPs = Shaders::getSkyPixelShader();

    ankerl::unordered_dense::map<int16_t, std::vector<uint32_t>> tags;

    for (uint32_t i = 0; i < map.m_sectors.size(); i++) {
        tags[map.m_sectors[i].tag].push_back(i);
    }

    for (auto& line : map.m_linedefs) {
        int type = line.special;
        if (type == 0)
            continue;
        short tag = line.special_args[0];
        bool isGenDoor = !(type < doom::GenLockedBase || type >= doom::GenCeilingBase);
        if (s_moving.contains(type) || (type >= doom::GenCrusherBase) || (isGenDoor && tag != 0)) {
            if (!tags.contains(tag))
                continue;
            for (auto& sec : tags.at(tag))
                m_movingSectors.insert(sec);
        } else if (line.sidenum[1] != -1 && (s_manualDoors.contains(type) || isGenDoor)) {
            m_movingSectors.insert(map.m_sidedefs.at(line.sidenum[1]).sector->m_sectorIndex);
        }
    }
}

bool pointInsideAABB(const glm::vec4& aabb, const glm::vec2& point) {
    return point.x >= aabb.x && point.x <= aabb.z && point.y >= aabb.y && point.y <= aabb.w;
}

OptimizedWalls Mesher::generateWalls() {
    std::vector<WallResult> meshes;

    for (const doom::Linedef& linedef : m_map.m_linedefs) {
        auto vec = wallsFromLinedef(linedef);

        for (const auto& mesh : vec)
            meshes.push_back(mesh);
    }

    return optimizeWalls(meshes);
}

WallResult Mesher::wallFromHeight(float floorHeight,
                                  float ceilingHeight,
                                  const doom::Vertex* start,
                                  const doom::Vertex* end,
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

    float len = glm::distance(glm::vec2(start->m_x.toFloat(), start->m_y.toFloat()),
                              glm::vec2(end->m_x.toFloat(), end->m_y.toFloat()));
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

    mesh->addVertex(DoomVertex({start->m_x.toFloat(), floorHeight, start->m_y.toFloat()}, uvs[0], sectorIdx));
    mesh->addVertex(DoomVertex({end->m_x.toFloat(), floorHeight, end->m_y.toFloat()}, uvs[1], sectorIdx));
    mesh->addVertex(DoomVertex({end->m_x.toFloat(), ceilingHeight, end->m_y.toFloat()}, uvs[2], sectorIdx));
    mesh->addVertex(DoomVertex({start->m_x.toFloat(), ceilingHeight, start->m_y.toFloat()}, uvs[3], sectorIdx));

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
    if (sky) {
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
    material->replaceStructuredBuffer("g_sectorBuf", m_sectorBuffer, m_map.m_sectors.size());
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
    material->replaceStructuredBuffer("g_sectorBuf", m_sectorBuffer, m_map.m_sectors.size());
    res.m_material = material;

    m_cachedMaterials[tex.get()] = material;
}

std::vector<WallResult> Mesher::wallsFromLinedef(const doom::Linedef& linedef) {
    WadManager* manager = WadManager::get();

    const doom::Vertex* start = linedef.v1;
    const doom::Vertex* end = linedef.v2;

    const doom::Sidedef* frontSide = nullptr;
    const doom::Sidedef* backSide = nullptr;
    const doom::Sector* frontSector = nullptr;
    const doom::Sector* backSector = nullptr;

    if (linedef.sidenum[0] != -1) {
        frontSide = &m_map.m_sidedefs.at(linedef.sidenum[0]);
        frontSector = frontSide->sector;
        if(frontSector->heightsec != -1) {
            frontSector = &m_map.m_sectors[frontSector->heightsec];
        }
    }
    if (linedef.sidenum[1] != -1) {
        backSide = &m_map.m_sidedefs.at(linedef.sidenum[1]);
        backSector = backSide->sector;
        if(backSector->heightsec != -1) {
            backSector = &m_map.m_sectors[backSector->heightsec];
        }
    }

    const bool upperUnpegged = linedef.flags & 0x0008;
    const bool lowerUnpegged = linedef.flags & 0x0010;

    if (!frontSide)
        return {};

    if (!backSide) {
        if (frontSide->midtexture.m_texture) {
            std::shared_ptr<Texture> tex = frontSide->midtexture.m_texture;
            glm::vec2 texOffset = {frontSide->textureoffset.toFloat(), frontSide->rowoffset.toFloat()};

            WallResult mesh = wallFromHeight(frontSector->floorheight.toFloat(),
                                             frontSector->ceilingheight.toFloat(),
                                             start,
                                             end,
                                             {tex->getWidth(), tex->getHeight()},
                                             texOffset,
                                             upperUnpegged,
                                             WallType::MIDDLE,
                                             frontSector->m_sectorIndex,
                                             false);
            mesh.m_floorHeight = &frontSector->floorheight;
            mesh.m_ceilingHeight = &frontSector->ceilingheight;
            mesh.m_floorSector = frontSector->m_sectorIndex;
            mesh.m_ceilingSector = frontSector->m_sectorIndex;

            assignMaterial(mesh, tex, false);

            return {mesh};
        }

        return {};
    }

    std::vector<WallResult> meshes;

    std::shared_ptr<Texture> texture = frontSide->toptexture.m_texture;
    bool sky = false;
    bool invert = frontSector->ceilingheight < backSector->ceilingheight;
    if (!invert && backSector && s_skyFlatToTexture.contains(backSector->ceilingpic.m_name)) {
        texture = tryGetSkyLine(backSector, backSector->ceilingpic.m_name);
        sky = true;
    } else if (invert && frontSector && s_skyFlatToTexture.contains(frontSector->ceilingpic.m_name)) {
        texture = tryGetSkyLine(frontSector, frontSector->ceilingpic.m_name);
        sky = true;
    }
    if (texture) {
        glm::vec2 texOffset = {frontSide->textureoffset.toFloat(),
                               upperUnpegged ? frontSide->rowoffset.toFloat() : -frontSide->rowoffset.toFloat()};

        WallResult mesh =
            wallFromHeight(invert ? frontSector->ceilingheight.toFloat() : backSector->ceilingheight.toFloat(),
                           invert ? backSector->ceilingheight.toFloat() : frontSector->ceilingheight.toFloat(),
                           start,
                           end,
                           {texture->getWidth(), texture->getHeight()},
                           texOffset,
                           upperUnpegged,
                           WallType::UPPER,
                           frontSector->m_sectorIndex,
                           invert);
        mesh.m_floorHeight = &backSector->ceilingheight;
        mesh.m_ceilingHeight = &frontSector->ceilingheight;

        if (invert) {
            mesh.m_floorSector = frontSector->m_sectorIndex;
            mesh.m_ceilingSector = backSector->m_sectorIndex;
        } else {
            mesh.m_floorSector = backSector->m_sectorIndex;
            mesh.m_ceilingSector = frontSector->m_sectorIndex;
        }

        assignMaterial(mesh, texture, sky);

        meshes.push_back(mesh);
    }

    texture = backSide->toptexture.m_texture;
    sky = false;
    invert = frontSector->ceilingheight > backSector->ceilingheight;
    if (!invert && frontSector && s_skyFlatToTexture.contains(frontSector->ceilingpic.m_name)) {
        texture = tryGetSkyLine(frontSector, frontSector->ceilingpic.m_name);
        sky = true;
    } else if (invert && backSector && s_skyFlatToTexture.contains(backSector->ceilingpic.m_name)) {
        texture = tryGetSkyLine(backSector, backSector->ceilingpic.m_name);
        sky = true;
    }
    if (texture) {
        glm::vec2 texOffset = {backSide->textureoffset.toFloat(),
                               upperUnpegged ? backSide->rowoffset.toFloat() : -backSide->rowoffset.toFloat()};

        WallResult mesh =
            wallFromHeight(invert ? backSector->ceilingheight.toFloat() : frontSector->ceilingheight.toFloat(),
                           invert ? frontSector->ceilingheight.toFloat() : backSector->ceilingheight.toFloat(),
                           end,
                           start,
                           {texture->getWidth(), texture->getHeight()},
                           texOffset,
                           upperUnpegged,
                           WallType::UPPER,
                           backSector->m_sectorIndex,
                           invert);
        mesh.m_floorHeight = &frontSector->ceilingheight;
        mesh.m_ceilingHeight = &backSector->ceilingheight;

        if (invert) {
            mesh.m_floorSector = backSector->m_sectorIndex;
            mesh.m_ceilingSector = frontSector->m_sectorIndex;
        } else {
            mesh.m_floorSector = frontSector->m_sectorIndex;
            mesh.m_ceilingSector = backSector->m_sectorIndex;
        }

        assignMaterial(mesh, texture, sky);

        meshes.push_back(mesh);
    }

    texture = frontSide->bottomtexture.m_texture;
    sky = false;
    invert = frontSector->floorheight > backSector->floorheight;
    if (!invert && backSector && s_skyFlatToTexture.contains(backSector->floorpic.m_name)) {
        texture = tryGetSkyLine(backSector, backSector->floorpic.m_name);
        sky = true;
    } else if (invert && frontSector && s_skyFlatToTexture.contains(frontSector->floorpic.m_name)) {
        texture = tryGetSkyLine(frontSector, frontSector->floorpic.m_name);
        sky = true;
    }
    if (texture) {
        glm::vec2 texOffset = {frontSide->textureoffset.toFloat(), frontSide->rowoffset.toFloat()};

        WallResult mesh =
            wallFromHeight(invert ? backSector->floorheight.toFloat() : frontSector->floorheight.toFloat(),
                           invert ? frontSector->floorheight.toFloat() : backSector->floorheight.toFloat(),
                           start,
                           end,
                           {texture->getWidth(), texture->getHeight()},
                           texOffset,
                           lowerUnpegged,
                           WallType::LOWER,
                           frontSector->m_sectorIndex,
                           invert);
        mesh.m_floorHeight = &frontSector->floorheight;
        mesh.m_ceilingHeight = &backSector->floorheight;

        if (invert) {
            mesh.m_floorSector = backSector->m_sectorIndex;
            mesh.m_ceilingSector = frontSector->m_sectorIndex;
        } else {
            mesh.m_floorSector = frontSector->m_sectorIndex;
            mesh.m_ceilingSector = backSector->m_sectorIndex;
        }

        assignMaterial(mesh, texture, sky);

        meshes.push_back(mesh);
    }

    texture = backSide->bottomtexture.m_texture;
    sky = false;
    invert = frontSector->floorheight < backSector->floorheight;
    if (!invert && frontSector && s_skyFlatToTexture.contains(frontSector->floorpic.m_name)) {
        texture = tryGetSkyLine(frontSector, frontSector->floorpic.m_name);
        sky = true;
    } else if (invert && backSector && s_skyFlatToTexture.contains(backSector->floorpic.m_name)) {
        texture = tryGetSkyLine(backSector, backSector->floorpic.m_name);
        sky = true;
    }
    if (texture) {
        glm::vec2 texOffset = {backSide->textureoffset.toFloat(), backSide->rowoffset.toFloat()}; //check this for bugs

        WallResult mesh =
            wallFromHeight(invert ? frontSector->floorheight.toFloat() : backSector->floorheight.toFloat(),
                           invert ? backSector->floorheight.toFloat() : frontSector->floorheight.toFloat(),
                           end,
                           start,
                           {texture->getWidth(), texture->getHeight()},
                           texOffset,
                           lowerUnpegged,
                           WallType::LOWER,
                           backSector->m_sectorIndex,
                           invert);
        mesh.m_floorHeight = &backSector->floorheight;
        mesh.m_ceilingHeight = &frontSector->floorheight;

        if (invert) {
            mesh.m_floorSector = frontSector->m_sectorIndex;
            mesh.m_ceilingSector = backSector->m_sectorIndex;
        } else {
            mesh.m_floorSector = backSector->m_sectorIndex;
            mesh.m_ceilingSector = frontSector->m_sectorIndex;
        }

        assignMaterial(mesh, texture, sky);

        meshes.push_back(mesh);
    }

    if (frontSide->midtexture.m_texture) {
        std::shared_ptr<Texture> tex = frontSide->midtexture.m_texture;
        glm::vec2 texOffset = {frontSide->textureoffset.toFloat(), frontSide->rowoffset.toFloat()};

        float floor = std::max(frontSector->floorheight.toFloat(), backSector->floorheight.toFloat());
        float ceiling = std::min(frontSector->ceilingheight.toFloat(), backSector->ceilingheight.toFloat());

        WallResult mesh = wallFromHeight(floor,
                                         ceiling,
                                         start,
                                         end,
                                         {tex->getWidth(), tex->getHeight()},
                                         texOffset,
                                         lowerUnpegged,
                                         WallType::MIDDLE_FLOATING,
                                         frontSector->m_sectorIndex,
                                         false);
        mesh.m_floorSector = frontSector->m_sectorIndex;
        mesh.m_ceilingSector = frontSector->m_sectorIndex;
        mesh.m_floorHeight = &frontSector->floorheight;
        mesh.m_ceilingHeight = &frontSector->ceilingheight;

        assignMaterial(mesh, tex, false);

        meshes.push_back(mesh);
    }

    if (backSide->midtexture.m_texture) {
        std::shared_ptr<Texture> tex = backSide->midtexture.m_texture;
        glm::vec2 texOffset = {backSide->textureoffset.toFloat(), backSide->rowoffset.toFloat()};

        float floor = std::max(frontSector->floorheight.toFloat(), backSector->floorheight.toFloat());
        float ceiling = std::min(frontSector->ceilingheight.toFloat(), backSector->ceilingheight.toFloat());

        WallResult mesh = wallFromHeight(floor,
                                         ceiling,
                                         end,
                                         start,
                                         {tex->getWidth(), tex->getHeight()},
                                         texOffset,
                                         lowerUnpegged,
                                         WallType::MIDDLE_FLOATING,
                                         backSector->m_sectorIndex,
                                         false);
        mesh.m_floorSector = backSector->m_sectorIndex;
        mesh.m_ceilingSector = backSector->m_sectorIndex;
        mesh.m_floorHeight = &backSector->floorheight;
        mesh.m_ceilingHeight = &backSector->ceilingheight;

        assignMaterial(mesh, tex, false);

        meshes.push_back(mesh);
    }

    return meshes;
}

std::pair<GroundResult, GroundResult> Mesher::makeGroundResult(std::shared_ptr<DoomMesh> meshFloor,
                                                               uint32_t sectorIdx) {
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

    const doom::Sector& sector = m_map.m_sectors[sectorIdx];
    const doom::Sector& heightsec = sector.heightsec == -1 ? sector : m_map.m_sectors[sector.heightsec];

    resultFloor.m_height = heightsec.floorheight.toFloat();
    resultCeiling.m_height = heightsec.ceilingheight.toFloat();

    if (sector.floorpic.m_texture) {
        std::string textureName = sector.floorpic.m_name;
        if (auto it = s_skyFlatToTexture.find(sector.floorpic.m_name); it != s_skyFlatToTexture.end()) {
            meshFloor->m_kind = DoomMesh::Kind::SkyFloor;
            if (sector.floorsky & doom::PL_SKYFLAT_LINE) {
                int index = sector.floorsky & ~doom::PL_SKYFLAT_LINE;
                const doom::Sidedef& s = m_map.m_sidedefs[m_map.m_linedefs[index].sidenum[0]];
                assignMaterial(resultFloor, s.toptexture.m_texture, true);
            } else {
                assignMaterial(resultCeiling, WadManager::get()->getTexture(it->second).m_texture, true);
            }
        } else {
            assignMaterial(resultFloor, sector.floorpic.m_texture, false);
        }
    }

    if (sector.ceilingpic.m_texture) {
        std::string textureName = sector.ceilingpic.m_name;
        if (auto it = s_skyFlatToTexture.find(sector.ceilingpic.m_name); it != s_skyFlatToTexture.end()) {
            meshCeiling->m_kind = DoomMesh::Kind::SkyCeiling;
            if (sector.ceilingsky & doom::PL_SKYFLAT_LINE) {
                int index = sector.ceilingsky & ~doom::PL_SKYFLAT_LINE;
                const doom::Sidedef& s = m_map.m_sidedefs[m_map.m_linedefs[index].sidenum[0]];
                assignMaterial(resultCeiling, s.toptexture.m_texture, true);
            } else {
                assignMaterial(resultCeiling, WadManager::get()->getTexture(it->second).m_texture, true);
            }
        } else {
            assignMaterial(resultCeiling, sector.ceilingpic.m_texture, false);
        }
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

Graph Mesher::buildGraph(uint32_t sectorIdx) {
    Graph graph;

    auto linedefs = getSectorLinedefsExcludeInner(sectorIdx);

    for (const doom::Linedef* line : linedefs) {
        graph.m_list.emplace_back();
        graph.m_list.emplace_back();
        HalfEdge& ha = graph.m_list[graph.m_list.size() - 2];
        ha.m_linedef = line;
        HalfEdge& hb = graph.m_list[graph.m_list.size() - 1];
        hb.m_linedef = line;
        {
            const doom::Vertex* a = line->v1;
            const doom::Vertex* b = line->v2;
            float dx = b->m_x.toFloat() - a->m_x.toFloat();
            float dy = b->m_y.toFloat() - a->m_y.toFloat();
            float angle = glm::degrees(atan2f(dy, dx));
            ha.m_angle = angle;
            ha.m_from = a->m_index;
            ha.m_to = b->m_index;
            graph.m_mapping[a->m_index].push_back(graph.m_list.size() - 2);
        }
        {
            const doom::Vertex* a = line->v2;
            const doom::Vertex* b = line->v1;
            float dx = b->m_x.toFloat() - a->m_x.toFloat();
            float dy = b->m_y.toFloat() - a->m_y.toFloat();
            float angle = glm::degrees(atan2f(dy, dx));
            hb.m_angle = angle;
            hb.m_from = a->m_index;
            hb.m_to = b->m_index;
            graph.m_mapping[a->m_index].push_back(graph.m_list.size() - 1);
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
            const doom::Vertex& a = m_map.m_vertices[shape.m_vertices[i]];
            const doom::Vertex& b = m_map.m_vertices[shape.m_vertices[(i + 1) % shape.m_vertices.size()]];

            area += a.m_x.toFloat() * b.m_y.toFloat() - b.m_x.toFloat() * a.m_y.toFloat();

            shape.m_aabb.x = glm::min(shape.m_aabb.x, a.m_x.toFloat());
            shape.m_aabb.y = glm::min(shape.m_aabb.y, a.m_y.toFloat());

            shape.m_aabb.z = glm::max(shape.m_aabb.z, a.m_x.toFloat());
            shape.m_aabb.w = glm::max(shape.m_aabb.w, a.m_y.toFloat());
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

    for (uint32_t secIdx = 0; secIdx < m_map.m_sectors.size(); secIdx++) {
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

bool Shape::contains(const Shape& other, const doom::Map& map) const {
    if (std::abs(other.m_area) > std::abs(m_area))
        return false;

    if (!pointInsideAABB(m_aabb, {other.aabbLeft(), other.aabbBottom()}) ||
        !pointInsideAABB(m_aabb, {other.aabbLeft(), other.aabbTop()}) ||
        !pointInsideAABB(m_aabb, {other.aabbRight(), other.aabbBottom()}) ||
        !pointInsideAABB(m_aabb, {other.aabbRight(), other.aabbTop()})) {
        return false;
    }

    for (uint16_t vertex : other.m_vertices) {
        const doom::Vertex& vert = map.m_vertices[vertex];
        if (!containsPoint({vert.m_x.toFloat(), vert.m_y.toFloat()}, map))
            return false;
    }
    return true;
}

bool Shape::containsPoint(const glm::vec2& point, const doom::Map& map) const {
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
        const doom::Vertex& va = map.m_vertices[m_vertices[j]];
        const doom::Vertex& vb = map.m_vertices[m_vertices[i]];

        float x0 = va.m_x.toFloat();
        float y0 = va.m_y.toFloat();
        float x1 = vb.m_x.toFloat();
        float y1 = vb.m_y.toFloat();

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

std::vector<DoomVertex> Shape::getVertices(const doom::Map& map) const {
    std::vector<DoomVertex> ret;
    for (uint16_t vertex : m_vertices) {
        auto& vert = map.m_vertices[vertex];
        ret.emplace_back(DoomVertex{{vert.m_x.toFloat(), 0, vert.m_y.toFloat()}, {}, m_sectorIdx});
    }
    return ret;
}

std::vector<const doom::Linedef*> Mesher::getSectorLinedefsExcludeInner(uint32_t sectorIdx) {
    std::vector<const doom::Linedef*> linedefs;

    for (const doom::Linedef& linedef : m_map.m_linedefs) {
        if (isLinedefInSectorExcludeInner(linedef, sectorIdx))
            linedefs.push_back(&linedef);
    }

    return linedefs;
}

bool Mesher::isLinedefInSectorExcludeInner(const doom::Linedef& linedef, uint32_t sectorIdx) {
    if (linedef.sidenum[0] != -1) {
        const doom::Sidedef& front = m_map.m_sidedefs[linedef.sidenum[0]];
        if (front.sector->m_sectorIndex == sectorIdx) {
            if (linedef.sidenum[1] == -1)
                return true;
            const doom::Sidedef& back = m_map.m_sidedefs[linedef.sidenum[1]];
            if (back.sector->m_sectorIndex == sectorIdx)
                return false; // don't return lines that have both sides as the sector. basically they're useless linedefs
            return true;
        }
    }
    if (linedef.sidenum[1] == -1)
        return false;

    const doom::Sidedef& back = m_map.m_sidedefs[linedef.sidenum[1]];

    if (back.sector->m_sectorIndex == sectorIdx)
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

void Mesher::determineUselessShapes(std::vector<Shape>& shapes, Graph& graph, uint32_t sectorIdx) {
    std::sort(shapes.begin(), shapes.end(), [](auto& shape1, auto& shape2) {
        return std::abs(shape1.m_area) < std::abs(shape2.m_area);
    });

    for (auto& shape : shapes) {
        if (shape.m_vertices.size() < 3) {
            shape.m_kind = Shape::Kind::Useless;
            std::cout << std::format("Shape has less than 3 vertices! Sector: {}\n", sectorIdx);
            for (uint16_t vertex : shape.m_vertices) {
                const doom::Vertex& v = m_map.m_vertices[vertex];
                std::cout << std::format("{} {}, ", v.m_x.toFloat(), v.m_y.toFloat());
            }
            std::cout << std::endl;
            continue;
        }
        uint32_t from = shape.m_vertices.back();
        uint32_t to = shape.m_vertices.front();
        const doom::Linedef* culprit = nullptr;
        for (size_t idx : graph.m_mapping.at(from)) {
            const HalfEdge& edge = graph.m_list[idx];
            if (edge.m_to != to)
                continue;
            culprit = edge.m_linedef;
            break;
        }
        assert(culprit);
        bool sameDirection = from == culprit->v1->m_index;
        bool ccw = shape.m_area > 0;

        int32_t interior = 0;
        if (ccw) {
            interior = sameDirection ? culprit->sidenum[1] : culprit->sidenum[0];
        } else {
            interior = sameDirection ? culprit->sidenum[0] : culprit->sidenum[1];
        }

        if (interior == -1 || m_map.m_sidedefs[interior].sector->m_sectorIndex != sectorIdx) {
            shape.m_kind = Shape::Kind::Hole;
        }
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

std::shared_ptr<Texture> Mesher::tryGetSkyLine(const doom::Sector* sec, const std::string& fallback) {
    const doom::Linedef* skyline = nullptr;
    if (sec->floorsky & doom::PL_SKYFLAT_LINE) {
        skyline = &m_map.m_linedefs[sec->floorsky & ~doom::PL_SKYFLAT_LINE];
    } else if (sec->ceilingsky & doom::PL_SKYFLAT_LINE) {
        skyline = &m_map.m_linedefs[sec->ceilingsky & ~doom::PL_SKYFLAT_LINE];
    }
    return skyline ? m_map.m_sidedefs[skyline->sidenum[0]].toptexture.m_texture
                   : WadManager::get()->getTexture(s_skyFlatToTexture[fallback]).m_texture;
}