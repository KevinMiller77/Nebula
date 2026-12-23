
#include <Core/PlatformInfo.h>

#include <assert.h>
#include "GraphicsContext.h"

#ifdef THN_GAPI_OPENGL
#include <Platform/Graphics/GL/GLContext.h>
#endif


namespace Thane{
    Ref<GraphicsContext> GraphicsContext::Create(void* window)
    {
        #ifdef THN_GAPI_OPENGL
            return CreateRef<GLContext>(window);
        #else
            LOG_ERR("[GraphicsContext] No rendering API chosen!!!\n");
            return nullptr;
        #endif
    }
}