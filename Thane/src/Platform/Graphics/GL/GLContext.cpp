#include "GLContext.h"

#include <Thane_pch.h>

#include <Core/PlatformInfo.h>
#include <Core/Application.h>
#include <Core/Window.h>
#include <Debugging/FrameCapture.h>

#include <glad/glad.h>

#include <cstring>

namespace Thane{


    GLContext::GLContext(void* window)
    {
        s_Window = window;
    }

    void GLContext::Init()
    {
        THN_PROFILE_FUNCTION();


        if(!InitContext_Int(s_Window)) {
            LOG_ERR("Could not init OpenGL context!\n");
            assert((false));
        }

        LOG_INF("OpenGL Init Success!\n");
        LOG_INF("\tGL Info\n");
        LOG_INF("\t Vendor: %s\n", glGetString(GL_VENDOR));
        LOG_INF("\t Renderer: %s\n", glGetString(GL_RENDERER));
        LOG_INF("\t Version: %s\n", glGetString(GL_VERSION));        
    }

    bool GLContext::SwapBuffers()
    {
        if (FrameCapture::IsEnabled()) {
            CollectCaptures();
            if (FrameCapture::ShouldCapture())
                CaptureBackBuffer();
        }

        return SwapBuffers_Int();
    }

    void GLContext::CaptureBackBuffer()
    {
        CaptureSlot& slot = m_CaptureSlots[m_NextCaptureSlot];
        if (slot.Fence)
            return;

        if (!GetDrawableSize_Int(slot.Width, slot.Height)) {
            Ref<Window> window = Application::Get()->GetWindow();
            slot.Width = window->GetWidth();
            slot.Height = window->GetHeight();
        }
        size_t size = (size_t)slot.Width * slot.Height * 4;
        if (size == 0)
            return;

        if (!slot.Buffer)
            glGenBuffers(1, &slot.Buffer);

        glBindBuffer(GL_PIXEL_PACK_BUFFER, slot.Buffer);
        if (slot.Capacity < size) {
            glBufferData(GL_PIXEL_PACK_BUFFER, size, nullptr, GL_STREAM_READ);
            slot.Capacity = size;
        }

        glBindFramebuffer(GL_READ_FRAMEBUFFER, 0);
        glReadBuffer(GL_BACK);
        glPixelStorei(GL_PACK_ALIGNMENT, 1);
        glReadPixels(0, 0, slot.Width, slot.Height, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
        glBindBuffer(GL_PIXEL_PACK_BUFFER, 0);

        slot.Fence = glFenceSync(GL_SYNC_GPU_COMMANDS_COMPLETE, 0);
        m_NextCaptureSlot = (m_NextCaptureSlot + 1) % 3;
    }

    void GLContext::CollectCaptures()
    {
        for (CaptureSlot& slot : m_CaptureSlots) {
            if (!slot.Fence)
                continue;

            GLenum state = glClientWaitSync((GLsync)slot.Fence, 0, 0);
            if (state != GL_ALREADY_SIGNALED && state != GL_CONDITION_SATISFIED)
                continue;

            glDeleteSync((GLsync)slot.Fence);
            slot.Fence = nullptr;

            size_t size = (size_t)slot.Width * slot.Height * 4;
            std::vector<uint8_t> pixels(size);
            glBindBuffer(GL_PIXEL_PACK_BUFFER, slot.Buffer);
            if (const void* mapped = glMapBufferRange(GL_PIXEL_PACK_BUFFER, 0, size, GL_MAP_READ_BIT)) {
                std::memcpy(pixels.data(), mapped, size);
                glUnmapBuffer(GL_PIXEL_PACK_BUFFER);

                // GL rows start at the bottom
                FrameCapture::Submit(std::move(pixels), slot.Width, slot.Height, FrameCapture::Layout::RGBA, true);
            }
            glBindBuffer(GL_PIXEL_PACK_BUFFER, 0);
        }
    }

    void GLContext::SetVSync(bool vsync) {
        SetVSync_Int(vsync);
    }
}