
#include <Core/PlatformInfo.h>

#include <assert.h>
#include "GraphicsContext.h"

#ifdef NEB_GAPI_OPENGL
#include <Platform/Graphics/GL/GLContext.h>
#endif


namespace Nebula{
    Ref<GraphicsContext> GraphicsContext::Create(void* window)
    {
        #ifdef NEB_GAPI_OPENGL
            return CreateRef<GLContext>(window);
        #else
            LOG_ERR("No rendering API chosen!!!\n");
            return nullptr;
        #endif
    }
}