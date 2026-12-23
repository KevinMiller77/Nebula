#include "Framebuffer.h"
#include <Core/PlatformInfo.h>
#include <Graphics/RendererAPI.h>
#ifdef THN_GAPI_OPENGL
#include <Platform/Graphics/GL/GLFramebuffer.h>
#endif
#ifdef THN_GAPI_METAL
#include <Platform/Graphics/Metal/MetalFramebuffer.h>
#endif


namespace Thane{
    Ref<Framebuffer> Framebuffer::Create(const FramebufferSpecification& spec)
    {
        switch(RendererAPI::GetAPI())
        {
			case RendererAPI::API::None:    LOG_ERR("[Framebuffer] RendererAPI::None is currently not supported!\n"); return nullptr;
#ifdef THN_GAPI_OPENGL
			case RendererAPI::API::OpenGL:  return CreateRef<GLFramebuffer>(spec);
#endif
#ifdef THN_GAPI_METAL
            case RendererAPI::API::Metal:   return CreateRef<MetalFramebuffer>(spec);
#endif
            default: { LOG_ERR("[Framebuffer] RendererAPI::None is currently not supported!\n"); return nullptr; }
		}

        LOG_ERR("[Framebuffer] No rendering API selected!\n");
        return nullptr;
    }
}