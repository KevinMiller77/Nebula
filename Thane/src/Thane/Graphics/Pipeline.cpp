#include "Pipeline.h"
#include "RendererAPI.h"
#include <Core/PlatformInfo.h>
#ifdef THN_GAPI_OPENGL
#include <Platform/Graphics/GL/GLPipeline.h>
#endif
#ifdef THN_GAPI_METAL
#include <Platform/Graphics/Metal/MetalPipeline.h>
#endif

namespace Thane{
    Ref<Pipeline> Pipeline::Create(const PipelineSpecification& spec)
	{
		switch (RendererAPI::GetAPI())
		{
			case RendererAPI::API::None:    LOG_ERR("[Pipeline] RendererAPI::None is currently not supported!\n"); return nullptr;
#ifdef THN_GAPI_OPENGL
			case RendererAPI::API::OpenGL:  return CreateRef<GLPipeline>(spec);
#endif
#ifdef THN_GAPI_METAL
			case RendererAPI::API::Metal:   return CreateRef<MetalPipeline>(spec);
#endif
			default: LOG_ERR("[Pipeline] Unknown RendererAPI!\n"); return nullptr;
		}

		LOG_ERR("[Pipeline] Unknown RendererAPI!\n");
		return nullptr;
	}
}