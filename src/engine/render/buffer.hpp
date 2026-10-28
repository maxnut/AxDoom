#pragma once

class DeviceManager;

class Buffer {
public:
    Buffer(nvrhi::BufferHandle bufferHandle, DeviceManager* deviceManager)
        : m_deviceManager(deviceManager)
        , m_bufferHandle(bufferHandle) {}
    Buffer() = default;

    template <typename T> void write(nvrhi::ICommandList* handle, T* data) { write(handle, data, sizeof(T)); }

    void write(nvrhi::ICommandList* handle, void* data, size_t size, size_t offset = 0);

    nvrhi::BufferHandle getHandle() const { return m_bufferHandle; }

private:
    nvrhi::BufferHandle m_bufferHandle = nullptr;
    DeviceManager* m_deviceManager = nullptr;
};