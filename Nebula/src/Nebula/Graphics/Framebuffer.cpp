#include "Framebuffer.h"
#include <Core/PlatformInfo.h>
#ifdef NEB_GAPI_OPENGL
#include <Platform/Graphics/GL/GLFramebuffer.h>
#endif
#ifdef NEB_GAPI_METAL
#include <Platform/Graphics/Metal/MetalFramebuffer.h>
#endif

#include <Nebula.h>

namespace Nebula{
    Ref<Framebuffer> Framebuffer::Create(const FramebufferSpecification& spec)
    {
        switch(RendererAPI::GetAPI())
        {
			case RendererAPI::API::None:    LOG_ERR("RendererAPI::None is currently not supported!"); return nullptr;
#ifdef NEB_GAPI_OPENGL
			case RendererAPI::API::OpenGL:  return CreateRef<GLFramebuffer>(spec);
#endif
#ifdef NEB_GAPI_METAL
            case RendererAPI::API::Metal:   return CreateRef<MetalFramebuffer>(spec);
#endif
            default: { LOG_ERR("RendererAPI::None is currently not supported!"); return nullptr; }
		}

        LOG_ERR("No rendering API selected!\n");
        return nullptr;
    }
}