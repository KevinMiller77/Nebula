#pragma once

#include <atomic>
#include <vector>

#include <Core/Ref.h>
#include <Graphics/Buffer.h>
#include <Metal/Metal.hpp>

namespace Thane {
    struct MetalVertexMemory {
        MTL::Buffer* Buffer = nullptr;
        Ref<std::atomic<uint32_t>> UnfinishedDraws = CreateRef<std::atomic<uint32_t>>(0);

        void CountDraw(MTL::CommandBuffer* commands) const;
    };

    class MetalVertexBuffer : public VertexBuffer {
    public:
        MetalVertexBuffer(uint32_t size);
        MetalVertexBuffer(float* vertices, uint32_t size);
        virtual ~MetalVertexBuffer();

        virtual void Bind() const override;
        virtual void Unbind() const override;

        virtual void SwapMemory() override;
        virtual void SetData(const void* data, uint32_t size, uint32_t offset) override;

        const MetalVertexMemory& GetMemory() const { return m_Memories[m_Current]; }

        virtual const BufferLayout& GetLayout() const override { return layout; }
        virtual void SetLayout(const BufferLayout& layout) override { this->layout = layout; }

        static Ref<VertexBuffer> Create(uint32_t size);
        static Ref<VertexBuffer> Create(float* vertices, uint32_t size);

    private:
        std::vector<MetalVertexMemory> m_Memories;
        size_t m_Current = 0;

        BufferLayout layout;
    };

    class MetalIndexBuffer : public IndexBuffer {
    public:
        MetalIndexBuffer(uint32_t* indices, uint32_t count);
        virtual ~MetalIndexBuffer();

        virtual void Bind() const override;
        virtual void Unbind() const override;

        virtual uint32_t GetCount() const override { return m_Count; }

        static Ref<IndexBuffer> Create(uint32_t* indices, uint32_t count);

    private:
        MTL::Buffer* buffer;
        uint32_t m_Count;
    };
}
