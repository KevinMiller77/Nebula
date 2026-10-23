#include "RenderPass.h"
#include "RendererAPI.h"
#include <Core/PlatformInfo.h>
#ifdef NEB_GAPI_OPENGL
#include <Platform/Graphics/GL/GLRenderPass.h>
#endif
#ifdef NEB_GAPI_METAL
#include <Platform/Graphics/Metal/MetalRenderPass.h>
#endif

namespace Nebula{
    Ref<RenderPass> RenderPass::Create(const RenderPassSpecification& spec)
	{
		switch (RendererAPI::GetAPI())
		{
			case RendererAPI::API::None:    LOG_ERR("RendererAPI::None is currently not supported!\n"); return nullptr;
#ifdef NEB_GAPI_OPENGL
			case RendererAPI::API::OpenGL:  return CreateRef<GLRenderPass>(spec);
#endif
#ifdef NEB_GAPI_METAL
			case RendererAPI::API::Metal:   return CreateRef<MetalRenderPass>(spec);
#endif
			default: { LOG_ERR("RendererAPI::None is currently not supported!\n"); return nullptr; }
		}

		LOG_ERR("[RenderPass] Unknown RendererAPI!\n");
		return nullptr;
	}
}