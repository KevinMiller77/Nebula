#pragma once

#include <Math/math.h>
#include <Utils/Logging.h>
#include "VertexArray.h"
#include <Core/ThaneCommon.h>
#include <Core/Ref.h>
#include <Graphics/GraphicsContext.h>

namespace Thane{
    enum class PrimativeType
    {
        NONE = 0, TRIANGLES, LINES
    };
    enum class PrimativeDataType
    {
        NONE = 0, UNSIGNED_INT, UNSIGNED_BYTE, UNSIGNED_SHORT
    };
    
    class RendererAPI
    {
    public: 
        enum class API
        {
            None = 0, OpenGL = 1, Metal = 2, DirectX12 = 3
        };

        virtual ~RendererAPI() = default;

        virtual void Init(Ref<GraphicsContext>) = 0;
        virtual void SetViewport(uint32 x, uint32 y, uint32 width, uint32 height) = 0;
        virtual void SetClearColor(const Vec4f& color) = 0;
        virtual void Clear() = 0;
        virtual void Clear(Vec4f color) = 0; 

        virtual void Prepare() = 0;
        virtual void Commit() = 0;

        virtual void SetMSAA(bool enabled) = 0;

        // Mat4f's projections map depth to -1..1. Some APIs want another range
        virtual Mat4f ToClipSpace(const Mat4f& viewProj) const { return viewProj; }

        // The window's pass. Later passes in the same frame keep what earlier ones drew
        virtual void BeginMainPass(bool clear, const Vec4f& color) = 0;
        virtual void EndMainPass() = 0;

        virtual void DrawIndexed(const int numVertices, PrimativeType type) = 0;
        virtual void DrawElementsBaseVertex(PrimativeType mode, uint32_t size, PrimativeDataType type, void* indices, uint32_t base) = 0;

        static API GetAPI() { return ThaneAPI; }
        static Ref<RendererAPI> Create();
        
    private:
        static API ThaneAPI;
    };
}