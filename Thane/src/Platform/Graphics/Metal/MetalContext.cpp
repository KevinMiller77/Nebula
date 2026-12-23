#include "MetalContext.h"

#include <AppKit/NSWindow.hpp>
#include <Thane_pch.h>

namespace Thane {

    MetalContext::MetalContext(void* window)
    {
        m_Window = (NS::Window*)window;
    }

    void MetalContext::Init()
    {
        THN_PROFILE_FUNCTION();


        if(!InitContext_Int(m_Window)) {
            LOG_ERR("[Metal] Couldn't make a context\n");
            assert((false));
        }

        LOG_INF("[Metal] Ready\n");
    }

    bool MetalContext::SwapBuffers()
    {
        return SwapBuffers_Int();
    }

    void MetalContext::SetVSync(bool vsync) {
        SetVSync_Int(vsync);
    }
}