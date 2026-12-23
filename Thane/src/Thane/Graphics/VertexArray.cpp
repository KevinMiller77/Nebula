#include "VertexArray.h"

#include "RendererConfig.h"
#include <Core/PlatformInfo.h>
#ifdef THN_GAPI_OPENGL
#include <Platform/Graphics/GL/GLVertexArray.h>
#endif
#ifdef THN_GAPI_METAL
#include <Platform/Graphics/Metal/MetalVertexArray.h>
#endif

namespace Thane{
    Ref<VertexArray> VertexArray::Create()
	{
		switch (RendererAPI::GetAPI())
		{
			case RendererAPI::API::None:    LOG_ERR("[VertexArray] RendererAPI::None is currently not supported!\n"); return nullptr;
#ifdef THN_GAPI_OPENGL
			case RendererAPI::API::OpenGL:  return CreateRef<GLVertexArray>();
#endif
#ifdef THN_GAPI_METAL
			case RendererAPI::API::Metal:   return CreateRef<MetalVertexArray>();
#endif
			default : { LOG_ERR("[VertexArray] Platform is currently not supported!\n"); return nullptr; }
		}

		LOG_ERR("[VertexArray] Unknown RendererAPI!\n");
		return nullptr;
	}
}