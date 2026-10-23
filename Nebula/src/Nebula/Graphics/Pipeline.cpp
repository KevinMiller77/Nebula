#include "Pipeline.h"
#include "RendererAPI.h"
#include <Core/PlatformInfo.h>
#ifdef NEB_GAPI_OPENGL
#include <Platform/Graphics/GL/GLPipeline.h>
#endif
#ifdef NEB_GAPI_METAL
#include <Platform/Graphics/Metal/MetalPipeline.h>
#endif

namespace Nebula{
    Ref<Pipeline> Pipeline::Create(const PipelineSpecification& spec)
	{
		switch (RendererAPI::GetAPI())
		{
			case RendererAPI::API::None:    LOG_ERR("RendererAPI::None is currently not supported!\n"); return nullptr;
#ifdef NEB_GAPI_OPENGL
			case RendererAPI::API::OpenGL:  return CreateRef<GLPipeline>(spec);
#endif
#ifdef NEB_GAPI_METAL
			case RendererAPI::API::Metal:   return CreateRef<MetalPipeline>(spec);
#endif
			default: LOG_ERR("[Pipeline] Unknown RendererAPI!\n"); return nullptr;
		}

		LOG_ERR("[Pipeline] Unknown RendererAPI!\n");
		return nullptr;
	}
}