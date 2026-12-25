#include "MetalBuffers.h"

#include <Thane_pch.h>
#include "MetalContext.h"

namespace Thane {

    void MetalVertexMemory::CountDraw(MTL::CommandBuffer* commands) const
    {
        (*UnfinishedDraws)++;
        commands->addCompletedHandler([draws = UnfinishedDraws](MTL::CommandBuffer*) { (*draws)--; });
    }

    MetalVertexBuffer::MetalVertexBuffer(uint32_t size)
    {
        THN_PROFILE_FUNCTION();
        m_Memories.push_back({ MTL::CreateSystemDefaultDevice()->newBuffer(size, MTL::ResourceStorageModeManaged) });
    }

    MetalVertexBuffer::MetalVertexBuffer(float* vertices, uint32_t size)
    {
        THN_PROFILE_FUNCTION();
        m_Memories.push_back({ MTL::CreateSystemDefaultDevice()->newBuffer(vertices, size, MTL::ResourceStorageModeManaged) });
    }

    MetalVertexBuffer::~MetalVertexBuffer()
    {
        for (const MetalVertexMemory& memory : m_Memories)
            memory.Buffer->release();
    }

    void MetalVertexBuffer::Bind() const
    {
        MetalRendererAPI::BindVertexMemory(GetMemory());
    }

    void MetalVertexBuffer::Unbind() const
    {

    }

    // Goes on with memory that no unfinished draw reads, so new data can't change what is still being drawn.
    void MetalVertexBuffer::SwapMemory()
    {
        THN_PROFILE_FUNCTION();
        for (m_Current = 0; m_Current < m_Memories.size(); m_Current++) {
            if (*m_Memories[m_Current].UnfinishedDraws == 0)
                return;
        }

        MTL::Buffer* full = m_Memories.back().Buffer;
        m_Memories.push_back({ full->device()->newBuffer(full->length(), MTL::ResourceStorageModeManaged) });
    }

    void MetalVertexBuffer::SetData(const void* data, uint32_t size, uint32_t offset)
    {
        THN_PROFILE_FUNCTION();
        memcpy((uint8_t*)GetMemory().Buffer->contents() + offset, data, size);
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
