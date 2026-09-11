#pragma once

#include "doom_vertex.hpp"
#include "engine/world/camera.hpp"

struct DoomRenderContext {
    nvrhi::ICommandList* m_cmd = nullptr;
    Camera m_camera;
    bool m_paused = false;
};