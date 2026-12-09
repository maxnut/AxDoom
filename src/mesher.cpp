#include "mesher.hpp"
#include "ankerl/unordered_dense.h"
#include "doom/map_types.hpp"
#include "doom/specials.hpp"
#include "shaders.hpp"
#include "split.hpp"
#include "utils.hpp"
#include "wad_manager.hpp"
#include "app.hpp"
#include "doom/game.hpp"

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
                                m_lowerUnpeggedSector,
                                m_unpegged,
                                m_sky};
        }

        std::array<uint64_t, 4> m_vertices;
        WallType m_type;
        float m_texResY = 0;
        float m_texOffY = 0;
        const doom::Fixed* m_floorHeight = nullptr;
        const doom::Fixed* m_ceilingHeight = nullptr;
        const doom::Sector* m_lowerUnpeggedSector = nullptr;
        bool m_unpegged = false;
        SkyWallParams m_sky;
    };
    ankerl::unordered_dense::map<std::shared_ptr<DoomMesh>, std::vector<Entry>> m_affected;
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

static std::unordered_set<int16_t> s_starbuilders{7, 8, 100, 127, 256, 257, 258, 259};

static std::unordered_set<int16_t> s_donuts{9, 146, 155, 191};

Mesher::Mesher(doom::Game& game)
    : m_game(game) {
    auto assetManager = App::get()->getAssetManager();
    m_vs = Shaders::getBaseVertexShader();
    m_ps = Shaders::getBasePixelShader();
    m_skyVs = Shaders::getSkyVertexShader();
    m_skyPs = Shaders::getSkyPixelShader();

    auto& map = m_game.m_map;

    // all of this section serves as a fix for broken/malformed sectors
    // like doom2 map21 sectors 49 and 50
    // or doom1 e1m3 sector 7
    // ----------------------------------------

    computeUsefulLines(false);

    m_sectorMapping.resize(map.m_sectors.size());
    m_closingVertices.resize(map.m_sectors.size());

    ankerl::unordered_dense::map<size_t, std::vector<doom::Sector*>> odds;
    for (auto& sector : map.m_sectors) {
        m_sectorMapping[sector.m_sectorIndex] = &sector;
        auto key = oddHash(sector);
        if (!key) continue;
        odds[key.value()].push_back(&sector);
    }

    for (auto& pair : odds) {
        if (pair.second.size() > 1) {
            doom::Sector* anchor = pair.second[0];
            for (size_t i = 1; i < pair.second.size(); i++) {
                m_sectorMapping[pair.second[i]->m_sectorIndex] = anchor;
            }
        } else {
            doom::Sector* sec = pair.second.back();
            if (m_sectorMapping[sec->m_sectorIndex] != sec) continue;
            auto odd = oddVertices(*sec);
            if (odd.size() <= 1) continue;

            for (uint32_t x : odd) {
                for (uint32_t y : odd) {
                    if (x == y || !vertexClosesIncompleteSector(x, y, sec->m_sectorIndex)) continue;
                    m_closingVertices[sec->m_sectorIndex].push_back({x, y});
                }
            }
        }
    }

    // ----------------------------------------

    computeUsefulLines(true);

    ankerl::unordered_dense::map<int16_t, std::vector<uint32_t>> tags;

    for (uint32_t i = 0; i < map.m_sectors.size(); i++) {
        tags[map.m_sectors[i].tag].push_back(m_sectorMapping[i]->m_sectorIndex);
    }

    for (auto& line : map.m_linedefs) {
        int type = line.special;
        if (type == 0) continue;
        short tag = line.special_args[0];
        bool isGenDoor = !(type < doom::GenLockedBase || type >= doom::GenCeilingBase);
        bool isGenStairs = (type >= doom::GenStairsBase && type < doom::GenLiftBase);

        if (s_moving.contains(type) || (type >= doom::GenCrusherBase) || (isGenDoor && tag != 0)) {
            if (!tags.contains(tag)) continue;
            for (auto& sec : tags.at(tag)) {
                m_movingSectors.insert(sec);
                if (s_starbuilders.contains(type) || isGenStairs) {
                    propagateStairs(map.m_sectors.at(sec));
                } else if (s_donuts.contains(type) && !map.m_sectors[sec].m_lines.empty()) {
                    const auto* firstLine = map.m_sectors[sec].m_lines[0];
                    const doom::Sector* ring =
                        (firstLine->frontsector->m_sectorIndex == sec) ? firstLine->backsector : firstLine->frontsector;
                    if (ring) m_movingSectors.insert(ring->m_sectorIndex);
                }
            }
        } else if (line.sidenum[1] != -1 && (s_manualDoors.contains(type) || isGenDoor)) {
            m_movingSectors.insert(
                m_sectorMapping.at(map.m_sidedefs.at(line.sidenum[1]).sector->m_sectorIndex)->m_sectorIndex);
        }
    }

    if (WadManager::get()->getGameMode() == doom::commercial) {
        if (map.m_mapNum == 7) {
            if (tags.contains(666)) {
                for (auto& sec : tags.at(666)) m_movingSectors.insert(sec);
            }
            if (tags.contains(667)) {
                for (auto& sec : tags.at(667)) m_movingSectors.insert(sec);
            }
        }
    } else if (tags.contains(666) &&
               ((map.m_episode == 1 && map.m_mapNum == 8) ||
                (map.m_episode == 4 && (map.m_mapNum == 6 || map.m_mapNum == 8)))) {
        for (auto& sec : tags.at(666)) m_movingSectors.insert(sec);
    }
}

static bool vertexInLine(const doom::Vertex& p, const doom::Vertex& a, const doom::Vertex& b) {
    int64_t ax = a.m_x, ay = a.m_y;
    int64_t bx = b.m_x, by = b.m_y;
    int64_t px = p.m_x, py = p.m_y;
    int64_t dx = bx - ax, dy = by - ay;
    if (dx * (py - ay) - dy * (px - ax) != 0) return false;
    int64_t dot = (px - ax) * dx + (py - ay) * dy;
    return dot > 0 && dot < dx * dx + dy * dy;
}

bool Mesher::vertexClosesIncompleteSector(uint32_t x, uint32_t y, uint32_t sectorIdx) {
    for (const doom::Linedef* ll : m_usefulLinesForSector[sectorIdx]) {
        if (ll->v1->m_index == x || ll->v2->m_index == x) continue;
        if (ll->v1->m_index != y && ll->v2->m_index != y) continue;
        if (vertexInLine(m_game.m_map.m_vertices[x], *ll->v1, *ll->v2)) return true;
    }
    return false;
}

static bool pointInsideAABB(const glm::dvec4& aabb, const glm::dvec2& point) {
    return point.x >= aabb.x && point.x <= aabb.z && point.y >= aabb.y && point.y <= aabb.w;
}

OptimizedWalls Mesher::generateWalls() {
    std::vector<WallResult> meshes;

    for (const doom::Linedef& linedef : m_game.m_map.m_linedefs) {
        auto vec = wallsFromLinedef(linedef);

        for (const auto& mesh : vec) meshes.push_back(mesh);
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
                                  DoomMesh::Kind kind,
                                  WallType type,
                                  uint32_t sectorIdx,
                                  uint32_t sidedefIndex,
                                  const doom::Sector* lowerUnpeggedSector) {
    std::shared_ptr<DoomMesh> mesh = std::make_shared<DoomMesh>(kind);

    float ogf = floorHeight, ogc = ceilingHeight;
    float remf = 0, remc = 0;

    if (type == WallType::MIDDLE_FLOATING) {
        if (!unpegged)
            floorHeight = ceilingHeight - texRes.y;
        else
            ceilingHeight = floorHeight + texRes.y;

        floorHeight += texOff.y;
        ceilingHeight += texOff.y;

        if (floorHeight < ogf) {
            remf = ogf - floorHeight;
            floorHeight = ogf;
        }

        if (ceilingHeight > ogc) {
            remc = ceilingHeight - ogc;
            ceilingHeight = ogc;
        }
    }

    float len = glm::distance(glm::vec2(start->m_x.toFloat(), start->m_y.toFloat()),
                              glm::vec2(end->m_x.toFloat(), end->m_y.toFloat()));
    float height = std::max(ceilingHeight - floorHeight, 0.f);

    if (height == 0) {
        ceilingHeight = floorHeight;
    }

    float x1 = 0, x2 = len, y1 = 0, y2 = 0;

    auto followFloor = [&]() {
        y1 = texRes.y;
        y2 = y1 - height;
    };
    auto followCeiling = [&]() {
        y1 = height;
        y2 = 0;
    };

    if (type == WallType::UPPER) {
        if (unpegged)
            followCeiling();
        else
            followFloor();
    } else if (type == WallType::LOWER) {
        if (unpegged) {
            float sectorHeight =
                lowerUnpeggedSector->ceilingheight.toFloat() - lowerUnpeggedSector->floorheight.toFloat();
            y1 = texRes.y + sectorHeight;
            y2 = texRes.y - height + sectorHeight;
        } else
            followCeiling();
    } else if (type == WallType::MIDDLE_FLOATING) {
        y1 = texRes.y - remf;
        y2 = remc;
    } else {
        if (unpegged)
            followFloor();
        else
            followCeiling();
    }

    glm::ivec2 sideAndTextureIndex = {sidedefIndex, 0};
    if (type == WallType::MIDDLE)
        sideAndTextureIndex.y = 1;
    else if (type == WallType::MIDDLE_FLOATING)
        sideAndTextureIndex.y = 2;
    else if (type == WallType::LOWER || type == WallType::SKY_FLOOR)
        sideAndTextureIndex.y = 3;
    else if (type == WallType::FLOOD_LOWER)
        sideAndTextureIndex.y = 4;
    else if (type == WallType::FLOOD_UPPER)
        sideAndTextureIndex.y = 5;

    mesh->addVertex(DoomVertex(
        {start->m_x.toFloat(), floorHeight, start->m_y.toFloat()}, {x1, y1}, sectorIdx, sideAndTextureIndex));
    mesh->addVertex(
        DoomVertex({end->m_x.toFloat(), floorHeight, end->m_y.toFloat()}, {x2, y1}, sectorIdx, sideAndTextureIndex));
    mesh->addVertex(
        DoomVertex({end->m_x.toFloat(), ceilingHeight, end->m_y.toFloat()}, {x2, y2}, sectorIdx, sideAndTextureIndex));
    mesh->addVertex(DoomVertex(
        {start->m_x.toFloat(), ceilingHeight, start->m_y.toFloat()}, {x1, y2}, sectorIdx, sideAndTextureIndex));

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
    res.m_lowerUnpeggedSector = lowerUnpeggedSector;
    return res;
}

std::optional<WallResult> Mesher::skyWallFromSide(const doom::Sidedef& side,
                                                  const doom::Sector* self,
                                                  const doom::Sector* other,
                                                  const doom::Vertex* start,
                                                  const doom::Vertex* end,
                                                  bool ceiling) {
    SkyWallParams sky;
    sky.m_self = self;
    sky.m_other = other;
    sky.m_ceiling = ceiling;
    sky.m_bias = std::max(side.rowoffset.toFloat(), 0.f);
    if (other) sky.m_otherSky = utils::isSky(ceiling ? other->ceilingpic.m_name : other->floorpic.m_name);

    auto pair = sky.bounds();
    bool moving =
        m_movingSectors.contains(self->m_sectorIndex) || (other && m_movingSectors.contains(other->m_sectorIndex));
    if (pair.first == pair.second && !moving) return std::nullopt;

    WallResult wall = wallFromHeight(pair.first,
                                     pair.second,
                                     start,
                                     end,
                                     {1, 1},
                                     {0, 0},
                                     false,
                                     DoomMesh::Kind::SkyWall,
                                     ceiling ? WallType::SKY_CEILING : WallType::SKY_FLOOR,
                                     self->m_sectorIndex,
                                     side.m_index);
    wall.m_sky = sky;
    wall.m_floorSector = self->m_sectorIndex;
    wall.m_ceilingSector = other ? other->m_sectorIndex : self->m_sectorIndex;
    return wall;
}

std::vector<WallResult> Mesher::wallsFromLinedef(const doom::Linedef& linedef) {
    WadManager* manager = WadManager::get();

    const doom::Vertex* start = linedef.v1;
    const doom::Vertex* end = linedef.v2;

    doom::Sidedef* frontSide = nullptr;
    doom::Sidedef* backSide = nullptr;
    const doom::Sector* frontSector = nullptr;
    const doom::Sector* backSector = nullptr;
    const doom::Sector* frontHeightSector = nullptr;
    const doom::Sector* backHeightSector = nullptr;

    auto& map = m_game.m_map;

    if (linedef.sidenum[0] != -1) {
        frontSide = &map.m_sidedefs.at(linedef.sidenum[0]);
        frontSector = frontHeightSector = m_sectorMapping.at(frontSide->sector->m_sectorIndex);
        if (frontSector->heightsec != -1) {
            frontHeightSector = m_sectorMapping.at(frontSector->heightsec);
        }
    }
    if (linedef.sidenum[1] != -1) {
        backSide = &map.m_sidedefs.at(linedef.sidenum[1]);
        backSector = backHeightSector = m_sectorMapping.at(backSide->sector->m_sectorIndex);
        if (backSector->heightsec != -1) {
            backHeightSector = m_sectorMapping.at(backSector->heightsec);
        }
    }

    const bool upperUnpegged = linedef.flags & 0x0008;
    const bool lowerUnpegged = linedef.flags & 0x0010;

    if (!frontSide) return {};

    auto addSkyWalls = [&](std::vector<WallResult>& out,
                           const doom::Sidedef& side,
                           const doom::Sector* self,
                           const doom::Sector* other,
                           const doom::Vertex* a,
                           const doom::Vertex* b) {
        if (utils::isSky(self->ceilingpic.m_name)) {
            if (auto wall = skyWallFromSide(side, self, other, a, b, true)) out.push_back(*wall);
        }
        if (utils::isSky(self->floorpic.m_name)) {
            if (auto wall = skyWallFromSide(side, self, other, a, b, false)) out.push_back(*wall);
        }
    };

    if (!backSide) {
        std::vector<WallResult> oneSided;
        addSkyWalls(oneSided, *frontSide, frontHeightSector, nullptr, start, end);

        if (frontSide->midtexture.m_texture) {
            std::shared_ptr<Texture> tex = frontSide->midtexture.m_texture;
            glm::vec2 texOffset = {frontSide->textureoffset.toFloat(), frontSide->rowoffset.toFloat()};

            WallResult mesh = wallFromHeight(frontHeightSector->floorheight.toFloat(),
                                             frontHeightSector->ceilingheight.toFloat(),
                                             start,
                                             end,
                                             {tex->getWidth(), tex->getHeight()},
                                             texOffset,
                                             lowerUnpegged,
                                             DoomMesh::Kind::Wall,
                                             WallType::MIDDLE,
                                             frontSector->m_sectorIndex,
                                             frontSide->m_index);
            mesh.m_floorHeight = &frontHeightSector->floorheight;
            mesh.m_ceilingHeight = &frontHeightSector->ceilingheight;
            mesh.m_floorSector = frontHeightSector->m_sectorIndex;
            mesh.m_ceilingSector = frontHeightSector->m_sectorIndex;

            oneSided.push_back(mesh);
        }

        return oneSided;
    }

    std::vector<WallResult> meshes;

    std::shared_ptr<Texture> texture = nullptr;
    bool invert;

    addSkyWalls(meshes, *frontSide, frontHeightSector, backHeightSector, start, end);
    addSkyWalls(meshes, *backSide, backHeightSector, frontHeightSector, end, start);

    const bool skyOnBothCeilings =
        utils::isSky(frontHeightSector->ceilingpic.m_name) && utils::isSky(backHeightSector->ceilingpic.m_name);

    texture = skyOnBothCeilings ? nullptr : frontSide->toptexture.m_texture;
    invert = frontHeightSector->ceilingheight < backHeightSector->ceilingheight;
    bool isFlood = !texture && !utils::isSky(backSector->ceilingpic.m_name) &&
        frontHeightSector->ceilingheight > backHeightSector->ceilingheight;

    if (texture || isFlood) {
        glm::vec2 texOffset = {frontSide->textureoffset.toFloat(), frontSide->rowoffset.toFloat()};

        WallResult mesh = wallFromHeight(
            invert ? frontHeightSector->ceilingheight.toFloat() : backHeightSector->ceilingheight.toFloat(),
            invert ? backHeightSector->ceilingheight.toFloat() : frontHeightSector->ceilingheight.toFloat(),
            start,
            end,
            isFlood ? glm::vec2{0, 0} : glm::vec2{texture->getWidth(), texture->getHeight()},
            texOffset,
            upperUnpegged,
            DoomMesh::Kind::Wall,
            isFlood ? WallType::FLOOD_UPPER : WallType::UPPER,
            (isFlood ? backSector : frontSector)->m_sectorIndex,
            frontSide->m_index);
        mesh.m_floorHeight = &backHeightSector->ceilingheight;
        mesh.m_ceilingHeight = &frontHeightSector->ceilingheight;

        if (invert) {
            mesh.m_floorSector = frontHeightSector->m_sectorIndex;
            mesh.m_ceilingSector = backHeightSector->m_sectorIndex;
        } else {
            mesh.m_floorSector = backHeightSector->m_sectorIndex;
            mesh.m_ceilingSector = frontHeightSector->m_sectorIndex;
        }

        meshes.push_back(mesh);
    }

    texture = skyOnBothCeilings ? nullptr : backSide->toptexture.m_texture;
    invert = frontHeightSector->ceilingheight > backHeightSector->ceilingheight;
    isFlood = !texture && !utils::isSky(frontSector->ceilingpic.m_name) &&
        backHeightSector->ceilingheight > frontHeightSector->ceilingheight;

    if (texture || isFlood) {
        glm::vec2 texOffset = {backSide->textureoffset.toFloat(), backSide->rowoffset.toFloat()};

        WallResult mesh = wallFromHeight(
            invert ? backHeightSector->ceilingheight.toFloat() : frontHeightSector->ceilingheight.toFloat(),
            invert ? frontHeightSector->ceilingheight.toFloat() : backHeightSector->ceilingheight.toFloat(),
            end,
            start,
            isFlood ? glm::vec2{0, 0} : glm::vec2{texture->getWidth(), texture->getHeight()},
            texOffset,
            upperUnpegged,
            DoomMesh::Kind::Wall,
            isFlood ? WallType::FLOOD_UPPER : WallType::UPPER,
            (isFlood ? frontSector : backSector)->m_sectorIndex,
            backSide->m_index);
        mesh.m_floorHeight = &frontHeightSector->ceilingheight;
        mesh.m_ceilingHeight = &backHeightSector->ceilingheight;

        if (invert) {
            mesh.m_floorSector = backHeightSector->m_sectorIndex;
            mesh.m_ceilingSector = frontHeightSector->m_sectorIndex;
        } else {
            mesh.m_floorSector = frontHeightSector->m_sectorIndex;
            mesh.m_ceilingSector = backHeightSector->m_sectorIndex;
        }

        meshes.push_back(mesh);
    }

    texture = frontSide->bottomtexture.m_texture;
    invert = frontHeightSector->floorheight > backHeightSector->floorheight;
    isFlood = !texture && !utils::isSky(backSector->floorpic.m_name) &&
        frontHeightSector->floorheight < backHeightSector->floorheight;
    if (texture || isFlood) {
        glm::vec2 texOffset = {frontSide->textureoffset.toFloat(), frontSide->rowoffset.toFloat()};

        WallResult mesh =
            wallFromHeight(invert ? backHeightSector->floorheight.toFloat() : frontHeightSector->floorheight.toFloat(),
                           invert ? frontHeightSector->floorheight.toFloat() : backHeightSector->floorheight.toFloat(),
                           start,
                           end,
                           isFlood ? glm::vec2{0, 0} : glm::vec2{texture->getWidth(), texture->getHeight()},
                           texOffset,
                           lowerUnpegged,
                           DoomMesh::Kind::Wall,
                           isFlood ? WallType::FLOOD_LOWER : WallType::LOWER,
                           (isFlood ? backSector : frontSector)->m_sectorIndex,
                           frontSide->m_index,
                           invert ? backHeightSector : frontHeightSector);
        mesh.m_floorHeight = &frontHeightSector->floorheight;
        mesh.m_ceilingHeight = &backHeightSector->floorheight;

        if (invert) {
            mesh.m_floorSector = backHeightSector->m_sectorIndex;
            mesh.m_ceilingSector = frontHeightSector->m_sectorIndex;
        } else {
            mesh.m_floorSector = frontHeightSector->m_sectorIndex;
            mesh.m_ceilingSector = backHeightSector->m_sectorIndex;
        }

        meshes.push_back(mesh);
    }

    texture = backSide->bottomtexture.m_texture;
    invert = frontHeightSector->floorheight < backHeightSector->floorheight;
    isFlood = !texture && !utils::isSky(frontSector->floorpic.m_name) &&
        backHeightSector->floorheight < frontHeightSector->floorheight;
    if (texture || isFlood) {
        glm::vec2 texOffset = {backSide->textureoffset.toFloat(), backSide->rowoffset.toFloat()}; //check this for bugs

        WallResult mesh =
            wallFromHeight(invert ? frontHeightSector->floorheight.toFloat() : backHeightSector->floorheight.toFloat(),
                           invert ? backHeightSector->floorheight.toFloat() : frontHeightSector->floorheight.toFloat(),
                           end,
                           start,
                           isFlood ? glm::vec2{0, 0} : glm::vec2{texture->getWidth(), texture->getHeight()},
                           texOffset,
                           lowerUnpegged,
                           DoomMesh::Kind::Wall,
                           isFlood ? WallType::FLOOD_LOWER : WallType::LOWER,
                           (isFlood ? frontSector : backSector)->m_sectorIndex,
                           backSide->m_index,
                           invert ? frontHeightSector : backHeightSector);
        mesh.m_floorHeight = &backHeightSector->floorheight;
        mesh.m_ceilingHeight = &frontHeightSector->floorheight;

        if (invert) {
            mesh.m_floorSector = frontHeightSector->m_sectorIndex;
            mesh.m_ceilingSector = backHeightSector->m_sectorIndex;
        } else {
            mesh.m_floorSector = backHeightSector->m_sectorIndex;
            mesh.m_ceilingSector = frontHeightSector->m_sectorIndex;
        }

        meshes.push_back(mesh);
    }

    // middle floating textures dont follow fake floors/ceilings apparently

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
                                         linedef.alpha < 1.f ? DoomMesh::Kind::TranWall : DoomMesh::Kind::Wall,
                                         WallType::MIDDLE_FLOATING,
                                         frontSector->m_sectorIndex,
                                         frontSide->m_index);
        mesh.m_floorSector = frontSector->m_sectorIndex;
        mesh.m_ceilingSector = frontSector->m_sectorIndex;
        mesh.m_floorHeight = &frontSector->floorheight;
        mesh.m_ceilingHeight = &frontSector->ceilingheight;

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
                                         linedef.alpha < 1.f ? DoomMesh::Kind::TranWall : DoomMesh::Kind::Wall,
                                         WallType::MIDDLE_FLOATING,
                                         backSector->m_sectorIndex,
                                         backSide->m_index);
        mesh.m_floorSector = backSector->m_sectorIndex;
        mesh.m_ceilingSector = backSector->m_sectorIndex;
        mesh.m_floorHeight = &backSector->floorheight;
        mesh.m_ceilingHeight = &backSector->ceilingheight;

        meshes.push_back(mesh);
    }

    return meshes;
}

std::pair<GroundResult, GroundResult> Mesher::makeGroundResult(std::shared_ptr<DoomMesh> meshFloor,
                                                               uint32_t sectorIdx) {
    GroundResult resultFloor;
    GroundResult resultCeiling;

    resultFloor.m_mesh = meshFloor;
    auto meshCeiling = std::make_shared<DoomMesh>(DoomMesh::Kind::Ceiling);
    meshCeiling->setVertices(meshFloor->getVertices());
    meshCeiling->getIndices().insert(
        meshCeiling->getIndices().end(), meshFloor->getIndices().rbegin(), meshFloor->getIndices().rend());
    resultCeiling.m_mesh = meshCeiling;

    const doom::Sector& sector = *m_sectorMapping.at(sectorIdx);
    const doom::Sector& heightsec = sector.heightsec == -1 ? sector : *m_sectorMapping.at(sector.heightsec);

    resultFloor.m_height = heightsec.floorheight.toFloat();
    resultCeiling.m_height = heightsec.ceilingheight.toFloat();

    if (sector.floorpic.m_texture) {
        std::string textureName = sector.floorpic.m_name;
        if (utils::isSky(sector.floorpic.m_name)) {
            meshFloor->m_kind = DoomMesh::Kind::SkyFloor;
        }
    }

    if (sector.ceilingpic.m_texture) {
        std::string textureName = sector.ceilingpic.m_name;
        if (utils::isSky(sector.ceilingpic.m_name)) {
            meshCeiling->m_kind = DoomMesh::Kind::SkyCeiling;
        }
    }

    return {resultFloor, resultCeiling};
}

struct WallKey {
    bool operator==(const WallKey& other) const { return m_kind == other.m_kind; }

    DoomMesh::Kind m_kind = DoomMesh::Kind::Wall;
};

template <> struct std::hash<WallKey> {
    std::size_t operator()(WallKey const& s) const noexcept {
        size_t seed = 0;
        nvrhi::hash_combine(seed, s.m_kind);
        return seed;
    }
};

OptimizedWalls Mesher::optimizeWalls(std::vector<WallResult> meshes) {
    OptimizedWalls out;

    ankerl::unordered_dense::map<WallKey, std::vector<WallResult>> materialMeshes;

    for (const auto& mesh : meshes) {
        materialMeshes[{mesh.m_mesh->getKind()}].push_back(mesh);
    }

    ankerl::unordered_dense::map<int64_t, SplitPrepare> splits;

    for (auto& pair : materialMeshes) {
        auto& vec = pair.second;
        if (vec.empty()) continue;

        WallResult res;
        std::shared_ptr<DoomMesh> mesh = std::make_shared<DoomMesh>(vec.front().m_mesh->getKind());
        res.m_mesh = mesh;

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
                entry.m_lowerUnpeggedSector = oldMesh.m_lowerUnpeggedSector;
                entry.m_sky = oldMesh.m_sky;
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
    bool operator==(const GroundKey& other) const { return m_kind == other.m_kind; }

    DoomMesh::Kind m_kind;
};

template <> struct std::hash<GroundKey> {
    std::size_t operator()(GroundKey const& s) const noexcept {
        size_t seed = 0;
        nvrhi::hash_combine(seed, s.m_kind);
        return seed;
    }
};

std::vector<GroundResult> Mesher::optimizeGround(std::vector<GroundResult> results) {
    std::vector<GroundResult> out;

    ankerl::unordered_dense::map<GroundKey, std::vector<GroundResult>> groundMeshes;

    for (const auto& result : results) {
        GroundKey key{result.m_mesh->getKind()};
        groundMeshes[key].push_back(result);
    }

    for (auto& pair : groundMeshes) {
        std::vector<GroundResult>& vec = pair.second;

        GroundResult result;

        std::shared_ptr<DoomMesh> mesh = std::make_shared<DoomMesh>(vec.at(0).m_mesh->getKind());
        ankerl::unordered_dense::set<uint32_t> sectorsContained;

        result.m_height = vec.at(0).m_height;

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

    auto& linedefs = m_usefulLinesForSector[sectorIdx];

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
            double dx = b->m_x.toDouble() - a->m_x.toDouble();
            double dy = b->m_y.toDouble() - a->m_y.toDouble();
            double angle = glm::degrees(atan2(dy, dx));
            ha.m_angle = angle;
            ha.m_from = a->m_index;
            ha.m_to = b->m_index;
            graph.m_mapping[a->m_index].push_back(graph.m_list.size() - 2);
        }
        {
            const doom::Vertex* a = line->v2;
            const doom::Vertex* b = line->v1;
            double dx = b->m_x.toDouble() - a->m_x.toDouble();
            double dy = b->m_y.toDouble() - a->m_y.toDouble();
            double angle = glm::degrees(atan2(dy, dx));
            hb.m_angle = angle;
            hb.m_from = a->m_index;
            hb.m_to = b->m_index;
            graph.m_mapping[a->m_index].push_back(graph.m_list.size() - 1);
        }

        ha.m_twin = graph.m_list.size() - 1;
        hb.m_twin = graph.m_list.size() - 2;
    }

    for (auto pair : m_closingVertices[sectorIdx]) {
        graph.m_list.emplace_back();
        graph.m_list.emplace_back();
        const size_t ia = graph.m_list.size() - 2, ib = graph.m_list.size() - 1;

        const doom::Vertex& va = m_game.m_map.m_vertices[pair.first];
        const doom::Vertex& vb = m_game.m_map.m_vertices[pair.second];

        HalfEdge& ha = graph.m_list[ia];
        ha.m_linedef = nullptr;
        ha.m_from = pair.first;
        ha.m_to = pair.second;
        ha.m_angle = glm::degrees(atan2(vb.m_y.toDouble() - va.m_y.toDouble(), vb.m_x.toDouble() - va.m_x.toDouble()));
        ha.m_twin = ib;

        HalfEdge& hb = graph.m_list[ib];
        hb.m_linedef = nullptr;
        hb.m_from = pair.second;
        hb.m_to = pair.first;
        hb.m_angle = glm::degrees(atan2(va.m_y.toDouble() - vb.m_y.toDouble(), va.m_x.toDouble() - vb.m_x.toDouble()));
        hb.m_twin = ia;

        graph.m_mapping[pair.first].push_back(ia);
        graph.m_mapping[pair.second].push_back(ib);
    }

    for (auto& pair : graph.m_mapping) {
        std::stable_sort(pair.second.begin(), pair.second.end(), [&](size_t first, size_t second) {
            return graph.m_list[first].m_angle < graph.m_list[second].m_angle;
        });
    }

    return graph;
}

std::vector<Shape> Mesher::detectShapes(int sectorIdx) {
    Graph graph = buildGraph(sectorIdx);

    if (graph.m_list.size() <= 2) {
        return {};
    }

    for (auto& he : graph.m_list) {
        uint16_t vertex = he.m_to;
        auto& outgoing = graph.m_mapping[vertex];
        for (size_t i = 0; i < outgoing.size(); i++) {
            if (outgoing[i] != he.m_twin) continue;
            he.m_next = outgoing[(i + 1) % outgoing.size()];
            break;
        }
    }

    std::unordered_set<Shape> set;

    for (auto& he : graph.m_list) {
        if (he.m_visited) continue;
        Shape shape;
        uint32_t start = he.m_from;
        HalfEdge* current = &he;

        bool invalid = false;

        ankerl::unordered_dense::set<uint32_t> soFar;

        do {
            if (soFar.contains(current->m_from)) {
                invalid = true;
                break;
            }
            shape.m_vertices.push_back(current->m_from);
            soFar.insert(current->m_from);
            current->m_visited = true;
            current = &graph.m_list[current->m_next];
            if (current->m_next == current->m_twin) {
                invalid = true;
                break;
            }
        } while (current->m_from != start);

        if (invalid) continue;

        shape.m_aabb = {std::numeric_limits<double>::max(),
                        std::numeric_limits<double>::max(),
                        std::numeric_limits<double>::min(),
                        std::numeric_limits<double>::min()};
        double area = 0.0;

        for (size_t i = 0; i < shape.m_vertices.size(); ++i) {
            const doom::Vertex& a = m_game.m_map.m_vertices[shape.m_vertices[i]];
            const doom::Vertex& b = m_game.m_map.m_vertices[shape.m_vertices[(i + 1) % shape.m_vertices.size()]];

            area += a.m_x.toDouble() * b.m_y.toDouble() - b.m_x.toDouble() * a.m_y.toDouble();

            shape.m_aabb.x = glm::min(shape.m_aabb.x, a.m_x.toDouble());
            shape.m_aabb.y = glm::min(shape.m_aabb.y, a.m_y.toDouble());

            shape.m_aabb.z = glm::max(shape.m_aabb.z, a.m_x.toDouble());
            shape.m_aabb.w = glm::max(shape.m_aabb.w, a.m_y.toDouble());
        }

        area *= 0.5;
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

    std::stable_sort(shapes.begin(), shapes.end(), [](auto& shape1, auto& shape2) {
        return std::abs(shape1.m_area) < std::abs(shape2.m_area);
    });

    for (size_t i = 1; i < shapes.size(); i++) {
        auto& shape1 = shapes[i];
        for (int64_t j = i - 1; j >= 0; j--) {
            auto& shape2 = shapes[j];
            auto nodeShape2 = map[&shape2];
            if (nodeShape2->m_parent) continue;
            if (!shape1.contains(shape2, m_game.m_map)) continue;
            auto nodeShape1 = map[&shape1];

            nodeShape1->m_children.push_back(nodeShape2);
            nodeShape2->m_parent = nodeShape1.get();
        }
    }

    std::vector<std::shared_ptr<ShapeTreeNode>> roots;
    for (auto& pair : map) {
        if (pair.second->m_parent != nullptr) continue;
        roots.push_back(pair.second);
    }

    return roots;
}

std::vector<GroundResult> Mesher::generateGround() {
    std::vector<GroundResult> meshes;

    for (uint32_t secIdx = 0; secIdx < m_game.m_map.m_sectors.size(); secIdx++) {
        std::vector<Shape> shapes = detectShapes(secIdx);
        if (shapes.empty()) continue;
        auto trees = buildTrees(shapes);
        for (auto& tree : trees) {
            std::vector<std::pair<const Shape*, std::vector<const Shape*>>> pairs;
            buildShapesWithHoles(tree, pairs);
            for (auto& shapeWithHoles : pairs) {
                auto mesh = triangulateShape(shapeWithHoles.first, shapeWithHoles.second);
                if (!mesh) {
                    // std::cout << "Failed to triangulate shape!" << std::endl;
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
    if (std::abs(other.m_area) > std::abs(m_area)) return false;

    if (!pointInsideAABB(m_aabb, {other.aabbLeft(), other.aabbBottom()}) ||
        !pointInsideAABB(m_aabb, {other.aabbLeft(), other.aabbTop()}) ||
        !pointInsideAABB(m_aabb, {other.aabbRight(), other.aabbBottom()}) ||
        !pointInsideAABB(m_aabb, {other.aabbRight(), other.aabbTop()})) {
        return false;
    }

    for (uint16_t vertex : other.m_vertices) {
        const doom::Vertex& vert = map.m_vertices[vertex];
        if (!containsPoint({vert.m_x.toDouble(), vert.m_y.toDouble()}, map)) return false;
    }
    return true;
}

bool Shape::containsPoint(const glm::dvec2& point, const doom::Map& map) const {
    constexpr double EPS = 1e-6f;

    auto pointOnSegment = [&](double px, double py, double x0, double y0, double x1, double y1) -> bool {
        double dx = x1 - x0;
        double dy = y1 - y0;

        double cross = (px - x0) * dy - (py - y0) * dx;
        if (std::abs(cross) > EPS) return false;

        double dot = (px - x0) * (px - x1) + (py - y0) * (py - y1);

        return dot <= EPS;
    };

    bool inside = false;

    int count = (int)m_vertices.size();

    for (int i = 0, j = count - 1; i < count; j = i++) {
        const doom::Vertex& va = map.m_vertices[m_vertices[j]];
        const doom::Vertex& vb = map.m_vertices[m_vertices[i]];

        double x0 = va.m_x.toDouble();
        double y0 = va.m_y.toDouble();
        double x1 = vb.m_x.toDouble();
        double y1 = vb.m_y.toDouble();

        double px = point.x;
        double py = point.y;

        if (pointOnSegment(px, py, x0, y0, x1, y1)) return true;

        bool intersects = ((y0 > py) != (y1 > py)) && (px < (x1 - x0) * (py - y0) / (y1 - y0) + x0);

        if (intersects) inside = !inside;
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

std::shared_ptr<DoomMesh> Mesher::triangulateShape(const Shape* shape, const std::vector<const Shape*>& holes) {
    std::vector<std::vector<DoomVertex>> polygon;

    polygon.push_back(shape->getVertices(m_game.m_map));

    for (auto& hole : holes) {
        polygon.push_back(hole->getVertices(m_game.m_map));
    }

    std::vector<uint32_t> indices = mapbox::earcut<uint32_t>(polygon);
    if (indices.empty()) return nullptr;
    std::reverse(indices.begin(), indices.end());

    std::shared_ptr<DoomMesh> mesh = std::make_shared<DoomMesh>(DoomMesh::Kind::Floor);
    mesh->setIndices(std::move(indices));

    for (auto& poly : polygon) {
        mesh->getVertices().insert(mesh->getVertices().end(), poly.begin(), poly.end());
    }

    for (DoomVertex& vert : mesh->getVertices()) vert.m_texCoord = {vert.m_position.x, -vert.m_position.z};

    return mesh;
}

void Mesher::determineUselessShapes(std::vector<Shape>& shapes, Graph& graph, uint32_t sectorIdx) {
    std::stable_sort(shapes.begin(), shapes.end(), [](auto& shape1, auto& shape2) {
        return std::abs(shape1.m_area) < std::abs(shape2.m_area);
    });

    for (auto& shape : shapes) {
        if (shape.m_vertices.size() < 3) {
            shape.m_kind = Shape::Kind::Useless;
            // std::cout << std::format("Shape has less than 3 vertices! Sector: {}\n", sectorIdx);
            // for (uint16_t vertex : shape.m_vertices) {
            // const doom::Vertex& v = m_map.m_vertices[vertex];
            // std::cout << std::format("{} {}, ", v.m_x.toFloat(), v.m_y.toFloat());
            // }
            // std::cout << std::endl;
            continue;
        }
        uint32_t from = shape.m_vertices.back();
        uint32_t to = shape.m_vertices.front();
        const doom::Linedef* culprit = nullptr;
        for (size_t idx : graph.m_mapping.at(from)) {
            const HalfEdge& edge = graph.m_list[idx];
            if (edge.m_to != to) continue;
            culprit = edge.m_linedef;
            break;
        }

        if (!culprit) continue;

        bool sameDirection = from == culprit->v1->m_index;
        bool ccw = shape.m_area > 0;

        int32_t interior = 0;
        if (ccw) {
            interior = sameDirection ? culprit->sidenum[1] : culprit->sidenum[0];
        } else {
            interior = sameDirection ? culprit->sidenum[0] : culprit->sidenum[1];
        }

        if (interior == -1 ||
            m_sectorMapping.at(m_game.m_map.m_sidedefs[interior].sector->m_sectorIndex)->m_sectorIndex != sectorIdx) {
            shape.m_kind = Shape::Kind::Hole;
        }
    }

    for (size_t i = 1; i < shapes.size(); i++) {
        auto& shape1 = shapes[i];
        if (shape1.m_kind != Shape::Kind::Shape) continue;
        for (int64_t j = i - 1; j >= 0; j--) {
            auto& shape2 = shapes[j];
            if (shape2.m_kind != Shape::Kind::Shape || !shape1.contains(shape2, m_game.m_map) ||
                !shape1.sharesAnyVertices(shape2))
                continue;
            shape2.m_kind = Shape::Kind::Useless;
        }
    }

    std::erase_if(shapes, [](const Shape& shape) { return shape.m_kind == Shape::Kind::Useless; });
}

std::vector<uint32_t> Mesher::oddVertices(const doom::Sector& sector) {
    ankerl::unordered_dense::map<uint32_t, size_t> appear;

    for (const doom::Linedef* line : m_usefulLinesForSector[sector.m_sectorIndex]) {
        appear[line->v1->m_index]++;
        appear[line->v2->m_index]++;
    }

    std::vector<uint32_t> odd;

    for (auto& pair : appear) {
        if (pair.second % 2 == 0) continue;
        odd.push_back(pair.first);
    }

    return odd;
}

std::optional<size_t> Mesher::oddHash(const doom::Sector& sector) {
    std::vector<uint32_t> odd = oddVertices(sector);

    if (odd.empty()) return std::nullopt;

    std::sort(odd.begin(), odd.end());

    size_t seed = 0;
    for (uint32_t idx : odd) nvrhi::hash_combine(seed, idx);
    return seed;
}

void Mesher::computeUsefulLines(bool useMapping) {
    auto& map = m_game.m_map;

    m_usefulLinesForSector.clear();
    m_usefulLinesForSector.resize(map.m_sectors.size());

    for (uint32_t i = 0; i < map.m_sectors.size(); i++) {
        m_usefulLinesForSector[i].reserve(map.m_sectors[i].m_lines.size());
    }

    for (auto& line : map.m_linedefs) {
        doom::Sector* front = nullptr;
        doom::Sector* back = nullptr;

        if (line.sidenum[0] != -1) {
            const doom::Sidedef& f = map.m_sidedefs[line.sidenum[0]];
            front = useMapping ? m_sectorMapping.at(f.sector->m_sectorIndex) : f.sector;
        }
        if (line.sidenum[1] != -1) {
            const doom::Sidedef& b = map.m_sidedefs[line.sidenum[1]];
            back = useMapping ? m_sectorMapping.at(b.sector->m_sectorIndex) : b.sector;
        }

        if (front != back) {
            if (front) {
                m_usefulLinesForSector[front->m_sectorIndex].push_back(&line);
            }
            if (back) {
                m_usefulLinesForSector[back->m_sectorIndex].push_back(&line);
            }
        }
    }
}

void Mesher::propagateStairs(const doom::Sector& sector) {
    bool ok = false;
    int oldsecnum = sector.m_sectorIndex;
    std::string texture = sector.floorpic.m_name;
    const doom::Sector* sec = &sector;

    do {
        ok = false;

        for (size_t i = 0; i < sec->m_lines.size(); i++) {
            const auto* line = sec->m_lines[i];
            if (!(line->flags & doom::ML_TWOSIDED)) continue;

            const doom::Sector* tsec = line->frontsector;
            if (!tsec || tsec->m_sectorIndex != oldsecnum) continue;

            tsec = line->backsector;
            if (!tsec) continue;

            if (tsec->floorpic.m_name != texture) continue;
            if (m_movingSectors.contains(tsec->m_sectorIndex)) continue;

            m_movingSectors.insert(tsec->m_sectorIndex);
            sec = tsec;
            oldsecnum = tsec->m_sectorIndex;
            ok = true;
            break;
        }
    } while (ok);
}