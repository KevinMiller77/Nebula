#include "RendererAPI.h"

#include <Core/PlatformInfo.h>
#ifdef NEB_GAPI_OPENGL
#include <Platform/Graphics/GL/GLRendererAPI.h>
#endif
#ifdef NEB_GAPI_METAL
#include <Platform/Graphics/Metal/MetalRendererAPI.h>
#endif

namespace Nebula{
#ifdef NEB_GAPI_METAL
    RendererAPI::API RendererAPI::NebAPI = RendererAPI::API::Metal;
#else
    RendererAPI::API RendererAPI::NebAPI = RendererAPI::API::OpenGL;
#endif

    Ref<RendererAPI> RendererAPI::Create()
    {
        switch(RendererAPI::GetAPI())
        {
            case(RendererAPI::API::None): LOG_ERR("No rendering API selected!\n"); return nullptr;
#ifdef NEB_GAPI_OPENGL
            case(RendererAPI::API::OpenGL): return CreateRef<GLRendererAPI>();
#endif
#ifdef NEB_GAPI_METAL
            case(RendererAPI::API::Metal): return CreateRef<MetalRendererAPI>();
#endif
            default: { LOG_ERR("No rendering API selected!\n"); return nullptr; }
        }
        return nullptr;
    }


}