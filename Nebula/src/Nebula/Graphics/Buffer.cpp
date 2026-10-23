#include "Buffer.h"

#include <Graphics/RendererAPI.h>
#include <Core/PlatformInfo.h>
#ifdef NEB_GAPI_OPENGL
#include <Platform/Graphics/GL/GLBuffers.h>
#endif
#ifdef NEB_GAPI_METAL
#include <Platform/Graphics/Metal/MetalBuffers.h>
#endif

#include <Nebula_pch.h>

namespace Nebula{
    Ref<VertexBuffer> VertexBuffer::Create(uint32_t size)
	{
		switch (RendererAPI::GetAPI())
		{
			case RendererAPI::API::None:    LOG_ERR("RendererAPI::None is currently not supported!\n"); return nullptr;
#ifdef NEB_GAPI_OPENGL
			case RendererAPI::API::OpenGL:  return CreateRef<GLVertexBuffer>(size);
#endif
#ifdef NEB_GAPI_METAL
			case RendererAPI::API::Metal:   return CreateRef<MetalVertexBuffer>(size);
#endif
			default: { LOG_ERR("RendererAPI::None is currently not supported!\n"); return nullptr; }
		}

		LOG_ERR("[VertexBuffer] Unknown RendererAPI!\n");
		return nullptr;
	}

	 Ref<VertexBuffer> VertexBuffer::Create(float* vertices, uint32_t size)
	{
		switch (RendererAPI::GetAPI())
		{
			case RendererAPI::API::None:    LOG_ERR("RendererAPI::None is currently not supported!\n"); return nullptr;
#ifdef NEB_GAPI_OPENGL
			case RendererAPI::API::OpenGL:  return CreateRef<GLVertexBuffer>(vertices, size);
#endif
#ifdef NEB_GAPI_METAL
			case RendererAPI::API::Metal: 	return CreateRef<MetalVertexBuffer>(vertices, size);
#endif
			default: { LOG_ERR("RendererAPI::None is currently not supported!\n"); return nullptr; }
		}

		LOG_ERR("[VertexBuffer] Unknown RendererAPI!\n");
		return nullptr;
	}

	Ref<IndexBuffer> IndexBuffer::Create(uint32_t* indices, uint32_t size)
	{
		switch (RendererAPI::GetAPI())
		{
			case RendererAPI::API::None:    LOG_ERR("RendererAPI::None is currently not supported!\n"); return nullptr;
#ifdef NEB_GAPI_OPENGL
			case RendererAPI::API::OpenGL:  return CreateRef<GLIndexBuffer>(indices, size);
#endif
#ifdef NEB_GAPI_METAL
			case RendererAPI::API::Metal: 	return CreateRef<MetalIndexBuffer>(indices, size);
#endif
			default: { LOG_ERR("RendererAPI::None is currently not supported!\n"); return nullptr; }
		}

		LOG_ERR("[IndexBuffer] Unknown RendererAPI!\n");
		return nullptr;
	}
}