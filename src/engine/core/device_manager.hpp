#pragma once

#include "engine/render/buffer.hpp"

class NvrhiMessageCallback : public nvrhi::IMessageCallback {
public:
    void message(nvrhi::MessageSeverity severity, const char* messageText) override;
};

class DeviceManager {
public:
    virtual ~DeviceManager() = default;

    nvrhi::DeviceHandle& getDevice() { return m_device; }
    nvrhi::CommandListHandle& getCommandList() { return m_commandList; }

    template<typename T>
    Buffer getConstantBuffer(T* data = nullptr, nvrhi::CpuAccessMode accessMode = nvrhi::CpuAccessMode::None, const std::string& debugName = "") {
        return getConstantBuffer(sizeof(T), data, accessMode, debugName);
    }

    Buffer getConstantBuffer(size_t size, void* data = nullptr, nvrhi::CpuAccessMode accessMode = nvrhi::CpuAccessMode::None, const std::string& debugName = "");

    template<typename T>
    Buffer getStructuredBuffer(size_t size, T* data = nullptr, nvrhi::CpuAccessMode accessMode = nvrhi::CpuAccessMode::None, const std::string& debugName = "") {
        return getStructuredBuffer(sizeof(T), size, data, accessMode, debugName);
    }

    Buffer getStructuredBuffer(size_t elemSize, size_t size, void* data = nullptr, nvrhi::CpuAccessMode accessMode = nvrhi::CpuAccessMode::None, const std::string& debugName = "");

protected:
    nvrhi::DeviceHandle m_device = nullptr;
    nvrhi::CommandListHandle m_commandList = nullptr;
    NvrhiMessageCallback m_messageCallback;

friend class App;
};