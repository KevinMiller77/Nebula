#include "RendererAPI.h"

#include <Core/PlatformInfo.h>
#ifdef THN_GAPI_OPENGL
#include <Platform/Graphics/GL/GLRendererAPI.h>
#endif
#ifdef THN_GAPI_METAL
#include <Platform/Graphics/Metal/MetalRendererAPI.h>
#endif

namespace Thane{
#ifdef THN_GAPI_METAL
    RendererAPI::API RendererAPI::ThaneAPI = RendererAPI::API::Metal;
#else
    RendererAPI::API RendererAPI::ThaneAPI = RendererAPI::API::OpenGL;
#endif

    Ref<RendererAPI> RendererAPI::Create()
    {
        switch(RendererAPI::GetAPI())
        {
            case(RendererAPI::API::None): LOG_ERR("[RendererAPI] No rendering API selected!\n"); return nullptr;
#ifdef THN_GAPI_OPENGL
            case(RendererAPI::API::OpenGL): return CreateRef<GLRendererAPI>();
#endif
#ifdef THN_GAPI_METAL
            case(RendererAPI::API::Metal): return CreateRef<MetalRendererAPI>();
#endif
            default: { LOG_ERR("[RendererAPI] No rendering API selected!\n"); return nullptr; }
        }
        return nullptr;
    }


}