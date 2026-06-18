#include "engine/render/buffer.hpp"

void Buffer::write(nvrhi::ICommandList* handle, void* data, size_t size, size_t offset) {
    handle->writeBuffer(m_bufferHandle, data, size, offset);
}