#include "ImGuiLayer.h"
#include <Core/PlatformInfo.h>

#include <Core/Ref.h>
#include <Graphics/RendererAPI.h>
#include <Graphics/RendererConfig.h>
#include <Core/Window.h>

#ifdef THN_GAPI_OPENGL
#include <Platform/Graphics/GL/ImGui/GLImGuiRenderer.h>
#endif
#ifdef THN_GAPI_METAL
#include <Platform/Graphics/Metal/ImGui/MetalImGuiRenderer.h>
#endif

#if defined(THN_PLATFORM_MACOS)
#include <Platform/OS/MacOS/MacImGuiLayer.h>
#elif defined(THN_PLATFORM_WINDOWS)
#include <Platform/OS/Windows/WindowsImGuiLayer.h>
#elif defined(THN_PLATFORM_LINUX)
#include <Platform/OS/Linux/LinuxImGuiLayer.h>
#endif
#include <Thane_pch.h>

namespace Thane{

    Ref<ImGuiRenderer> ImGuiLayer::m_Renderer = nullptr;

    Ref<ImGuiRenderer> ImGuiRenderer::Create() {
        switch(RendererAPI::GetAPI()) {
            
            case RendererAPI::API::None:    LOG_ERR("[ImGui] RendererAPI::None is currently not supported!\n"); return nullptr; 
#ifdef THN_GAPI_OPENGL
            case RendererAPI::API::OpenGL:  return CreateRef<GLImGuiRenderer>();
#endif
#ifdef THN_GAPI_METAL
            case RendererAPI::API::Metal:   return CreateRef<MetalImGuiRenderer>();
#endif
            default: LOG_ERR("[ImGui] RendererAPI::None is currently not supported!\n"); return nullptr; 
        }
    }

    // Not the releases, because the press may have been the game's
    void ImGuiLayer::OnPlatformEvent(Event& event) {
        const ImGuiIO& io = ImGui::GetIO();

        switch (event.GetEventType()) {
            case EventType::KeyPressed:
                if (io.WantTextInput)
                    event.Handle();
                break;

            case EventType::MouseButtonPressed:
            case EventType::MouseScrolled:
                if (io.WantCaptureMouse)
                    event.Handle();
                break;

            default:
                break;
        }
    }

    Ref<ImGuiLayer> ImGuiLayer::Create() {
        // If this is the first imgui layer, create a renderer
        if (!ImGuiLayer::m_Renderer) {
            ImGuiLayer::m_Renderer = ImGuiRenderer::Create();
        }
#if defined(THN_PLATFORM_MACOS)
        return CreateRef<MacImGuiLayer>();
#elif defined(THN_PLATFORM_WINDOWS)
        return CreateRef<WindowsImGuiLayer>();
#elif defined(THN_PLATFORM_LINUX)
        return CreateRef<LinuxImGuiLayer>();
#else
        LOG_ERR("[ImGui] No OS was given! Cannot create the ImGui layer\n");
        return nullptr;
#endif
    }
}
