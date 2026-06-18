#pragma once

#include "engine/core/window.hpp"

class VulkanWindow : public Window {
public:
    VulkanWindow(int width, int height, const char* title);
};