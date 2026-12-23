#include "Buffer.h"

#include <Graphics/RendererAPI.h>
#include <Core/PlatformInfo.h>
#ifdef THN_GAPI_OPENGL
#include <Platform/Graphics/GL/GLBuffers.h>
#endif
#ifdef THN_GAPI_METAL
#include <Platform/Graphics/Metal/MetalBuffers.h>
#endif

#include <Thane_pch.h>

namespace Thane{
    Ref<VertexBuffer> VertexBuffer::Create(uint32_t size)
	{
		switch (RendererAPI::GetAPI())
		{
			case RendererAPI::API::None:    LOG_ERR("[VertexBuffer] RendererAPI::None is currently not supported!\n"); return nullptr;
#ifdef THN_GAPI_OPENGL
			case RendererAPI::API::OpenGL:  return CreateRef<GLVertexBuffer>(size);
#endif
#ifdef THN_GAPI_METAL
			case RendererAPI::API::Metal:   return CreateRef<MetalVertexBuffer>(size);
#endif
			default: { LOG_ERR("[VertexBuffer] RendererAPI::None is currently not supported!\n"); return nullptr; }
		}

		LOG_ERR("[VertexBuffer] Unknown RendererAPI!\n");
		return nullptr;
	}

	 Ref<VertexBuffer> VertexBuffer::Create(float* vertices, uint32_t size)
	{
		switch (RendererAPI::GetAPI())
		{
			case RendererAPI::API::None:    LOG_ERR("[VertexBuffer] RendererAPI::None is currently not supported!\n"); return nullptr;
#ifdef THN_GAPI_OPENGL
			case RendererAPI::API::OpenGL:  return CreateRef<GLVertexBuffer>(vertices, size);
#endif
#ifdef THN_GAPI_METAL
			case RendererAPI::API::Metal: 	return CreateRef<MetalVertexBuffer>(vertices, size);
#endif
			default: { LOG_ERR("[VertexBuffer] RendererAPI::None is currently not supported!\n"); return nullptr; }
		}

		LOG_ERR("[VertexBuffer] Unknown RendererAPI!\n");
		return nullptr;
	}

	Ref<IndexBuffer> IndexBuffer::Create(uint32_t* indices, uint32_t size)
	{
		switch (RendererAPI::GetAPI())
		{
			case RendererAPI::API::None:    LOG_ERR("[IndexBuffer] RendererAPI::None is currently not supported!\n"); return nullptr;
#ifdef THN_GAPI_OPENGL
			case RendererAPI::API::OpenGL:  return CreateRef<GLIndexBuffer>(indices, size);
#endif
#ifdef THN_GAPI_METAL
			case RendererAPI::API::Metal: 	return CreateRef<MetalIndexBuffer>(indices, size);
#endif
			default: { LOG_ERR("[IndexBuffer] RendererAPI::None is currently not supported!\n"); return nullptr; }
		}

		LOG_ERR("[IndexBuffer] Unknown RendererAPI!\n");
		return nullptr;
	}
}