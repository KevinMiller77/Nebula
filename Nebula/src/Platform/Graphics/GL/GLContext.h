#pragma once

#include <Core/Window.h>
#include <Graphics/GraphicsContext.h>

struct GLFWwindow;

namespace Nebula{
    class GLContext : public GraphicsContext
    {
    public:
        GLContext(void* window);

        virtual void Init() override;

        virtual bool SwapBuffers() override;
        virtual void SetVSync(bool vsync) override;

    private:
        void CaptureBackBuffer();
        void CollectCaptures();

        // Frame capture reads into pixel buffers and collects them once the GPU is done, so the frame never waits
        struct CaptureSlot {
            uint32_t Buffer = 0;
            void* Fence = nullptr;
            uint32_t Width = 0;
            uint32_t Height = 0;
            size_t Capacity = 0;
        };
        CaptureSlot m_CaptureSlots[3];
        uint32_t m_NextCaptureSlot = 0;

        // These functions are defined in the platform specific file [Platform]GLContext.cpp
        bool InitContext_Int(void* window);

        bool SwapBuffers_Int();
        // False when the platform can't tell; the window size is used then
        bool GetDrawableSize_Int(uint32_t& width, uint32_t& height);
        void SetVSync_Int(bool vsync);
        /////////////////////////////////////////////////////////////////////////////////////

        void* s_DeviceContext = nullptr;

        void* s_Window = nullptr;
    };
}