#include "engine/core/device_manager.hpp"
#include "nvrhi/nvrhi.h"
#include "spdlog/spdlog.h"

void NvrhiMessageCallback::message(nvrhi::MessageSeverity severity, const char* messageText) {
    switch(severity) {
        case nvrhi::MessageSeverity::Info: spdlog::info(messageText); break;
        case nvrhi::MessageSeverity::Warning: spdlog::warn(messageText); break;
        case nvrhi::MessageSeverity::Error: spdlog::error(messageText); break;
        case nvrhi::MessageSeverity::Fatal: spdlog::critical(messageText); break;
    }
}

Buffer DeviceManager::getConstantBuffer(size_t size, void* data, nvrhi::CpuAccessMode accessMode, const std::string& debugName) {
    nvrhi::BufferDesc cbDesc;
    cbDesc.byteSize = size;
    cbDesc.debugName = debugName;
    cbDesc.isConstantBuffer = true;
    cbDesc.cpuAccess = accessMode;
    cbDesc.initialState = nvrhi::ResourceStates::ConstantBuffer;
    cbDesc.keepInitialState = true;
    auto handle = m_device->createBuffer(cbDesc);
    Buffer buffer(handle, this);
    if(data) {
        nvrhi::CommandListHandle cmd = getCommandList();
        buffer.write(cmd, data, size);
    }
    return buffer;
}

Buffer DeviceManager::getStructuredBuffer(size_t elemSize, size_t size, void* data, nvrhi::CpuAccessMode accessMode, const std::string& debugName) {
    nvrhi::BufferDesc desc;
    desc.byteSize = elemSize * size;
    desc.structStride = elemSize;
    desc.canHaveRawViews = false;
    desc.canHaveUAVs = false;
    desc.debugName = debugName;
    desc.initialState = nvrhi::ResourceStates::ShaderResource;
    desc.keepInitialState = true;
    desc.cpuAccess = accessMode;
    auto handle = m_device->createBuffer(desc);
    Buffer buffer(handle, this);
    if(data) {
        nvrhi::CommandListHandle cmd = getCommandList();
        buffer.write(cmd, data, elemSize * size);
    }
    return buffer;
}