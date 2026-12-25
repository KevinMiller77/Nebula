#include "MetalBuffers.h"

#include <Thane_pch.h>
#include "MetalContext.h"

namespace Thane {

    MetalVertexBuffer::MetalVertexBuffer(uint32_t size)
    {
        THN_PROFILE_FUNCTION();
        buffer = MTL::CreateSystemDefaultDevice()->newBuffer(size, MTL::ResourceStorageModeManaged);
    }

    MetalVertexBuffer::MetalVertexBuffer(float* vertices, uint32_t size)
    {
        THN_PROFILE_FUNCTION();
        buffer = MTL::CreateSystemDefaultDevice()->newBuffer(vertices, size, MTL::ResourceStorageModeManaged);
    }

    MetalVertexBuffer::~MetalVertexBuffer()
    {
        buffer->release();
    }

    void MetalVertexBuffer::Bind() const
    {
        MetalRendererAPI::BindVertexBuffer(buffer);
    }

    void MetalVertexBuffer::Unbind() const
    {

    }

    void MetalVertexBuffer::SetData(const void* data, uint32_t size, uint32_t offset)
    {
        THN_PROFILE_FUNCTION();
        memcpy((uint8_t*)buffer->contents() + offset, data, size);
    }

    MetalIndexBuffer::MetalIndexBuffer(uint32_t* indices, uint32_t count)
        : m_Count(count)
    {
        THN_PROFILE_FUNCTION();
        buffer = MTL::CreateSystemDefaultDevice()->newBuffer(indices, count * sizeof(uint32_t), MTL::ResourceStorageModeManaged);
    }

    MetalIndexBuffer::~MetalIndexBuffer()
    {
        buffer->release();
    }

    void MetalIndexBuffer::Bind() const
    {
        MetalRendererAPI::BindIndexBuffer(buffer);
    }

    void MetalIndexBuffer::Unbind() const
    {
    }

}
