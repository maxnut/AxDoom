#pragma once

#include "nvrhi/nvrhi.h"

class Texture {
public:
    Texture(nvrhi::TextureHandle handle, uint32_t width, uint32_t height) : m_handle(handle), m_width(width), m_height(height) {}
    Texture(nvrhi::TextureHandle handle, uint32_t width, uint32_t height, uint32_t depth) : m_handle(handle), m_width(width), m_height(height), m_depth(depth) {}

    nvrhi::TextureHandle getHandle() const { return m_handle; }
    uint32_t getWidth() const { return m_width; }
    uint32_t getHeight() const { return m_height; }
    uint32_t getDepth() const { return m_depth; }

private:
    nvrhi::TextureHandle m_handle = nullptr;

    uint32_t m_width = 0;
    uint32_t m_height = 0;
    uint32_t m_depth = 0;

friend class AssetManager;
};