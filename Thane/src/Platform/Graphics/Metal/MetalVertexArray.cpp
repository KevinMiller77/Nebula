#include "MetalVertexArray.h"

#include <Foundation/NSTypes.hpp>
#include <Graphics/VertexArray.h>
#include <Metal/Metal.hpp>
#include <Platform/Graphics/Metal/MetalRendererAPI.h>

namespace Thane {


    MetalVertexArray::MetalVertexArray() {}

    MetalVertexArray::~MetalVertexArray() {}

    void MetalVertexArray::Bind() const {
        if (m_VertexBuffers.size() == 0) {
            LOG_ERR("[Metal][VertexArray] No Vertex Buffers!\n");
            abort();
        }

        if (m_VertexBuffers.size() > 1) {
            LOG_ERR("[Metal][VertexArray] Multiple Vertex Buffers not supported!\n");
            abort();
        }
        
        m_VertexBuffers[0]->Bind();
        m_IndexBuffer->Bind();
    }

    void Unbind() {}

    void MetalVertexArray::AddVertexBuffer(Ref<VertexBuffer> vertexBuffer) {
        if (!vertexBuffer->GetLayout().GetElements().size()) {
            LOG_ERR("[Metal][VertexArray] Vertex Buffer has no layout!\n");
            abort();
        }

        m_VertexBuffers.push_back(vertexBuffer);
    }

    void MetalVertexArray::SetIndexBuffer(Ref<IndexBuffer> indexBuffer) {
        m_IndexBuffer = indexBuffer;
    }
}
