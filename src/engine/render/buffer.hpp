#pragma once

#include "nvrhi/nvrhi.h"
#include <cstddef>

class DeviceManager;

class Buffer {
public:
    Buffer() = default;

    template<typename T>
    void write(nvrhi::ICommandList* handle, T* data) {
        write(handle, data, sizeof(T));
    }

    void write(nvrhi::ICommandList* handle, void* data, size_t size, size_t offset = 0);

    nvrhi::BufferHandle getHandle() const { return m_bufferHandle; }

private:
    Buffer(nvrhi::BufferHandle bufferHandle, DeviceManager* deviceManager) : m_deviceManager(deviceManager), m_bufferHandle(bufferHandle) {}

private:
    nvrhi::BufferHandle m_bufferHandle = nullptr;
    DeviceManager* m_deviceManager = nullptr;

friend class DeviceManager;
};