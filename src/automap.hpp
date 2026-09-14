#pragma once

#include "doom/angle.hpp"
#include "doom/bounding_box.hpp"
#include "doom/cheats_manager.hpp"
#include "engine/render/buffer.hpp"
#include "engine/render/mesh.hpp"
#include "engine/render/shader.hpp"
#include <future>

namespace doom {
class Game;
class Linedef;
};

class Clipper;

struct LineVertex {
    glm::vec2 m_position{};
    glm::vec3 m_color{1, 1, 1};
};

class Automap {
public:
    Automap(doom::Game* game);
    ~Automap();

    void update(bool open);
    void draw();

private:
    void clearScreen();
    void drawLinedefs();
    void drawMobjs();
    void drawPlayer();
    void rebuild();

    void startDiscovery();
    void discover(doom::Fixed x, doom::Fixed y, doom::Angle angle);
    void traverseBSP(int nodenum, doom::Fixed x, doom::Fixed y, doom::Angle angle, Clipper& clipper);
    void processSubsector(int subsector, doom::Fixed x, doom::Fixed y, doom::Angle angle, float fov, Clipper& clipper);
    void
    reallocateBuffer(nvrhi::BufferHandle& buffer, size_t requiredSize, size_t reallocateSize, const bool indexBuffer);
    void testAngleInterval();

    bool isOccluder(doom::Linedef* ll);

private:
    struct alignas(16) AutomapInstanceData {
        float m_x = 0, m_y = 0;
        float m_angle = 0, m_radius;
        glm::vec4 m_overrideColor;
    };

    double m_timer = 0;
    doom::Game* m_game = nullptr;
    std::future<void> m_future;
    std::vector<doom::Linedef*> m_discoveredFrame;
    std::vector<LineVertex> m_vertices;
    std::vector<AutomapInstanceData> m_instanceData;
    nvrhi::BufferHandle m_vtxBuffer = nullptr;
    nvrhi::BindingLayoutHandle m_instanceLayout = nullptr;
    nvrhi::BindingSetHandle m_set = nullptr;
    nvrhi::BindingSetHandle m_instanceSet = nullptr;
    nvrhi::GraphicsPipelineHandle m_gPipeline = nullptr;
    nvrhi::GraphicsPipelineHandle m_clearPipeline = nullptr;
    nvrhi::GraphicsPipelineHandle m_iPipeline = nullptr;
    Buffer m_sceneConstants;
    Buffer m_instanceBuffer;
    MeshTemplate<LineVertex> m_playerMesh;
    MeshTemplate<LineVertex> m_thingMesh;
    doom::IDDTState m_prevIDDTState = doom::IDDTState::Count;
    glm::vec2 m_automapOffset{};
    bool m_rebuild = false;
    float m_zoom = 0.5f;
};