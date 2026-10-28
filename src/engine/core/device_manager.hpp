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

protected:
    nvrhi::DeviceHandle m_device = nullptr;
    nvrhi::CommandListHandle m_commandList = nullptr;
    NvrhiMessageCallback m_messageCallback;

friend class App;
};