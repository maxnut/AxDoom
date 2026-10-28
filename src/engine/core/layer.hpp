#pragma once

#include "frame_context.hpp"

class Layer {
public:
    virtual ~Layer() = default;

    virtual void update(const FrameContext& ctx) {};
    virtual void draw(const FrameContext& ctx) {};
    virtual void gui(const FrameContext& ctx) {};

    virtual void onInit() {}
    virtual void onDestroy() {}
};