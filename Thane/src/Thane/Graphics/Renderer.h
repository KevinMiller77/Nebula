#pragma once

#include <filesystem>

#include <Core/ThaneCommon.h>
#include <Core/Ref.h>
#include <Math/math.h>

#include "Camera.h"
#include "Shader.h"
#include "VertexArray.h"
#include "RendererConfig.h"
#include "Pipeline.h"
#include "Renderer2D.h"
#include "RenderPass.h"
#include "Material.h"
#include "Mesh.h"

namespace Thane{
    class Renderer
    {
    public:
        static void Init(Ref<GraphicsContext>);
        static void Shutdown();

        static void OnWindowResize(uint32 w, uint32 h);
        static void ReloadShaders();

        static void BeginRenderPass(Ref<RenderPass> renderPass, bool clear);
        static void EndRenderPass();

		static void SubmitMesh(Ref<Mesh> mesh, const Mat4f& transform, Ref<MaterialInstance> overrideMaterial = nullptr, int entityID = -1);
    
		static void DrawAABB(const AABB& aabb, const Mat4f& transform, const Vec4f& color = Vec4f(1.0f));
		static void DrawAABB(Ref<Mesh> mesh, const Mat4f& transform, const Vec4f& color = Vec4f(1.0f));

        static Ref<ShaderLibrary> GetShaderLibrary() { return s_ShaderLibrary; }

        static RendererAPI::API GetAPI() { return RendererAPI::GetAPI(); }

    private:
        static Ref<ShaderLibrary> s_ShaderLibrary;
    };
}