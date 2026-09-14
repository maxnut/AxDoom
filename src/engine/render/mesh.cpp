#include "engine/render/mesh.hpp"
#include "app.hpp"

void MeshBase::build(void* vertexData, size_t vertexByteSize, void* indexData, size_t indexByteSize) {
    DeviceManager* deviceManager = App::get()->getDeviceManager();
    auto commandList = deviceManager->getCommandList();

    nvrhi::BufferDesc vertexBufferDesc;
    vertexBufferDesc.byteSize = vertexByteSize;
    vertexBufferDesc.isVertexBuffer = true;
    vertexBufferDesc.enableAutomaticStateTracking(nvrhi::ResourceStates::VertexBuffer);
    vertexBufferDesc.debugName = "VertexBuffer";
    // vertexBufferDesc.initialState = nvrhi::ResourceStates::CopyDest;
    m_vertexBuffer = deviceManager->getDevice()->createBuffer(vertexBufferDesc);

    assert(m_vertexBuffer);

    // commandList->beginTrackingBufferState(m_vertexBuffer, nvrhi::ResourceStates::CopyDest);
    commandList->writeBuffer(m_vertexBuffer, vertexData, vertexByteSize);
    // commandList->setPermanentBufferState(m_vertexBuffer, nvrhi::ResourceStates::VertexBuffer);

    if(!indexData || indexByteSize <= 0) return;

    nvrhi::BufferDesc indexBufferDesc;
    indexBufferDesc.byteSize = indexByteSize;
    indexBufferDesc.isIndexBuffer = true;
    indexBufferDesc.debugName = "IndexBuffer";
    indexBufferDesc.initialState = nvrhi::ResourceStates::CopyDest;
    m_indexBuffer = deviceManager->getDevice()->createBuffer(indexBufferDesc);

    assert(m_indexBuffer);

    commandList->beginTrackingBufferState(m_indexBuffer, nvrhi::ResourceStates::CopyDest);
    commandList->writeBuffer(m_indexBuffer, indexData, indexByteSize);
    commandList->setPermanentBufferState(m_indexBuffer, nvrhi::ResourceStates::IndexBuffer);
}

void MeshBase::updateVertices(void* vertexData, size_t vertexByteSize) {
    DeviceManager* deviceManager = App::get()->getDeviceManager();
    auto commandList = deviceManager->getCommandList();

    // commandList->beginTrackingBufferState(m_vertexBuffer, nvrhi::ResourceStates::CopyDest);
    commandList->writeBuffer(
        m_vertexBuffer,
        vertexData,
        vertexByteSize);
    // commandList->setPermanentBufferState(m_vertexBuffer, nvrhi::ResourceStates::VertexBuffer);
}
