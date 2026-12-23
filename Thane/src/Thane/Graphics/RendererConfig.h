#pragma once

#include "RendererAPI.h"
#include <Core/ThaneCommon.h>
#include <Core/Ref.h>

namespace Thane{
    class RendererConfig
    {
    public:
        virtual ~RendererConfig() = default;

        static void Init(Ref<GraphicsContext> context)
        {
            m_API->Init(context);
        }
        
        static void SetViewport(uint32 x, uint32 y, uint32 width, uint32 height)
        {
            m_API->SetViewport(x, y, width, height);
        }
        
        static void SetClearColor(const Vec4f& color)
        {
            m_API->SetClearColor(color);
        }

        static void Clear()
        {
            m_API->Clear();
        }

        static void Clear(Vec4f color)
        {
            m_API->Clear(color);
        }

        static void Prepare() 
        {
            m_API->Prepare();
        }
        
        static void Commit()
        {
            m_API->Commit();
        }

        static void BeginMainPass(bool clear, const Vec4f& color)
        {
            m_API->BeginMainPass(clear, color);
        }

        static void EndMainPass()
        {
            m_API->EndMainPass();
        }

        static void DrawIndexed(const int numVertices, PrimativeType type)
        {
            m_API->DrawIndexed(numVertices, type);
        }


        static void DrawElementsBaseVertex(PrimativeType mode, uint32_t size, PrimativeDataType type, void* indices, uint32_t base)
        {
            m_API->DrawElementsBaseVertex(mode, size, type, indices, base);
        }

        static Mat4f ToClipSpace(const Mat4f& viewProj)
        {
            return m_API->ToClipSpace(viewProj);
        }

        static void SetMSAA(bool enabled)
        {
            m_API->SetMSAA(enabled);
        }



    private:
        static Ref<RendererAPI> m_API;
    };
}