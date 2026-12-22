#include <Platform/Graphics/GL/GLContext.h>

#include <glad/glad.h>
#include <Core/PlatformInfo.h>

namespace Nebula {

#ifdef NEB_PLATFORM_LINUX

    bool GLContext::InitContext_Int(void* window) {
        return true;
    }

    bool GLContext::SwapBuffers_Int() {
        return true;
    }

    bool GLContext::GetDrawableSize_Int(uint32_t& width, uint32_t& height) {
        return false;
    }

    void GLContext::SetVSync_Int(bool vsync) {}
#endif
}
