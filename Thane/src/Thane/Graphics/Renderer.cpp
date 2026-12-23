#include "Renderer.h"
#include "RendererAPI.h"
#include <Graphics/VertexArray.h>
#include <Graphics/ShaderNames.h>
#include <Core/EngineAssets.h>

#include <map>

namespace Thane{
    Renderer::SceneData_t* Renderer::SceneData = new Renderer::SceneData_t;
    Ref<ShaderLibrary> Renderer::s_ShaderLibrary = nullptr;
    struct RendererData
	{
		Ref<RenderPass> m_ActiveRenderPass;
		RenderCommandQueue m_CommandQueue;
		// Ref<ShaderLibrary> m_ShaderLibrary;

		std::map<std::pair<Shader*, bool>, Ref<Pipeline>> m_MeshPipelines;
	};

	static RendererData s_Data;

	static Ref<Pipeline> GetMeshPipeline(Ref<Shader> shader, const BufferLayout& layout, bool depthTest)
	{
		auto key = std::make_pair(shader.get(), depthTest);
		auto it = s_Data.m_MeshPipelines.find(key);
		if (it != s_Data.m_MeshPipelines.end())
			return it->second;

		PipelineSpecification spec;
		spec.Shader = shader;
		spec.Layout = layout;
		spec.DepthTest = depthTest;
		spec.DepthWrite = depthTest;

		Ref<Pipeline> pipeline = Pipeline::Create(spec);
		s_Data.m_MeshPipelines[key] = pipeline;
		return pipeline;
	}

	std::vector<std::string> Renderer2DShaders = {ShaderNames::TexQuad, ShaderNames::Line};
    void Renderer::Init(Ref<GraphicsContext> context)
	{
        RendererConfig::Init(context);

        s_ShaderLibrary = CreateRef<ShaderLibrary>();

        s_ShaderLibrary->Load(EngineAssets::Path(ShaderPaths::PBRStatic));

		Renderer2D::Init();
    }
    void Renderer::Shutdown()
	{
        Renderer2D::Shutdown();
		s_Data.m_MeshPipelines.clear();
		s_ShaderLibrary = nullptr;
	}

	void Renderer::SubmitMesh(Ref<Mesh> mesh, const Mat4f& transform, Ref<MaterialInstance> overrideMaterial)
	{
		// TODO: Sort this out
		// auto material = overrideMaterial ? overrideMaterial : mesh->GetMaterialInstance();
		// auto shader = material->GetShader();

		int entityID = mesh->GetEntityID();

		mesh->m_VertexArray->Bind();

		auto materials = mesh->GetMaterials();
		for (Submesh submesh : mesh->m_Submeshes)
		{
			// Material
			Ref<MaterialInstance> material;
			if (overrideMaterial) {
				material = overrideMaterial;
			} else if (materials.size() == 0) {
				material = MaterialInstance::Create(mesh->m_BaseMaterial);
			} else {
				material = materials[submesh.MaterialIndex];
			}
			
			Ref<Shader> shader = material->GetShader();
			bool depthTest = material->GetFlag(MaterialFlag::DepthTest);
			GetMeshPipeline(shader, mesh->m_VertexBufferLayout, depthTest)->Bind();
			material->Bind();

			if (false && mesh->m_IsAnimated)
			{
				for (size_t i = 0; i < mesh->m_BoneTransforms.size(); i++)
				{
					std::string uniformName = std::string(ShaderUniforms::BoneTransforms) + "[" + std::to_string(i) + "]";
					mesh->m_MeshShader->SetUniform(uniformName, mesh->m_BoneTransforms[i]);
				}
			}

			shader->SetUniformBuffer(ShaderUniforms::Entity, &entityID, sizeof(int));
			
			auto transformUniform = transform * submesh.Transform;
			shader->SetUniformBuffer(ShaderUniforms::Transform, &transformUniform, sizeof(Vec4f) * 4);

            RendererConfig::DrawElementsBaseVertex(PrimativeType::TRIANGLES, submesh.IndexCount, PrimativeDataType::UNSIGNED_INT, 0, submesh.BaseVertex);
		}
	}

    void Renderer::DrawAABB(Ref<Mesh> mesh, const Mat4f& transform, const Vec4f& color)
	{
		for (Submesh& submesh : mesh->m_Submeshes)
		{
			auto& aabb = submesh.BoundingBox;
			auto aabbTransform = transform * submesh.Transform;
			DrawAABB(aabb, aabbTransform);
		}
	}

	void Renderer::DrawAABB(const AABB& aabb, const Mat4f& transform, const Vec4f& color /*= Vec4f(1.0f)*/)
	{
		Vec4f min = { aabb.Min.X, aabb.Min.Y, aabb.Min.Z, 1.0f };
		Vec4f max = { aabb.Max.X, aabb.Max.Y, aabb.Max.Z, 1.0f };

		Vec4f corners[8] =
		{
			transform * Vec4f { aabb.Min.X, aabb.Min.Y, aabb.Max.Z, 1.0f },
			transform * Vec4f { aabb.Min.X, aabb.Max.Y, aabb.Max.Z, 1.0f },
			transform * Vec4f { aabb.Max.X, aabb.Max.Y, aabb.Max.Z, 1.0f },
			transform * Vec4f { aabb.Max.X, aabb.Min.Y, aabb.Max.Z, 1.0f },

			transform * Vec4f { aabb.Min.X, aabb.Min.Y, aabb.Min.Z, 1.0f },
			transform * Vec4f { aabb.Min.X, aabb.Max.Y, aabb.Min.Z, 1.0f },
			transform * Vec4f { aabb.Max.X, aabb.Max.Y, aabb.Min.Z, 1.0f },
			transform * Vec4f { aabb.Max.X, aabb.Min.Y, aabb.Min.Z, 1.0f }
		};

		for (uint32_t i = 0; i < 4; i++)
			Renderer2D::DrawLine(corners[i].XYZ(), corners[(i + 1) % 4].XYZ(), color);

		for (uint32_t i = 0; i < 4; i++)
			Renderer2D::DrawLine(corners[i + 4].XYZ(), corners[((i + 1) % 4) + 4].XYZ(), color);

		for (uint32_t i = 0; i < 4; i++)
			Renderer2D::DrawLine(corners[i].XYZ(), corners[i + 4].XYZ(), color);
	}


    void Renderer::OnWindowResize(uint32 w, uint32 h)
	{
        RendererConfig::SetViewport(0, 0, w, h);
	}

    void Renderer::BeginRenderPass(Ref<RenderPass> renderPass, bool clear) {
		THN_PROFILE_FUNCTION();
        s_Data.m_ActiveRenderPass = renderPass;

        const RenderPassSpecification& spec = renderPass->GetSpecification();
        if (!spec.TargetFramebuffer) {
            RendererConfig::BeginMainPass(clear, spec.ClearColor);
            return;
        }

        spec.TargetFramebuffer->Bind();
        if (clear) {
            Vec4f clearColor = renderPass->GetSpecification().TargetFramebuffer->GetSpecification().ClearColor;
            //Renderer::Submit([=]() {
                RendererConfig::Clear(clearColor);
            //});
        }
	}

    void Renderer::EndRenderPass()
	{
		THN_PROFILE_FUNCTION();
		assert(s_Data.m_ActiveRenderPass != nullptr && "No active render pass! Have you called Renderer::EndRenderPass twice?");

		Ref<Framebuffer> target = s_Data.m_ActiveRenderPass->GetSpecification().TargetFramebuffer;
		if (target)
			target->Unbind();
		else
			RendererConfig::EndMainPass();
		s_Data.m_ActiveRenderPass = nullptr;
	}

	
    void Renderer::ReloadShaders()
	{
		for (std::pair<std::string, Ref<Shader>> shader : s_ShaderLibrary->GetAll()) {
			// If its a 2D shader, don't handle it here
			if (std::find(Renderer2DShaders.begin(), Renderer2DShaders.end(), shader.first) != Renderer2DShaders.end()) {
				continue;
			}
			
			shader.second->Reload(true);
		}

		Renderer2D::ReloadShaders();

		LOG_INF("Shaders Reloaded\n");
	}

    
    void Renderer::WaitAndRender() {
        s_Data.m_CommandQueue.Execute();
    }
    
    RenderCommandQueue& Renderer::GetRenderCommandQueue() {
        return s_Data.m_CommandQueue;
    }

	   
}
