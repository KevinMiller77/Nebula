#include "ImGuiLayer.h"
#include <Core/PlatformInfo.h>

#include <Core/Ref.h>
#include <Graphics/RendererAPI.h>
#include <Graphics/RendererConfig.h>
#include <Core/Window.h>

#ifdef NEB_GAPI_OPENGL
#include <Platform/Graphics/GL/ImGui/GLImGuiRenderer.h>
#endif
#ifdef NEB_GAPI_METAL
#include <Platform/Graphics/Metal/ImGui/MetalImGuiRenderer.h>
#endif

#if defined(NEB_PLATFORM_MACOS)
#include <Platform/OS/MacOS/MacImGuiLayer.h>
#elif defined(NEB_PLATFORM_WINDOWS)
#include <Platform/OS/Windows/WindowsImGuiLayer.h>
#elif defined(NEB_PLATFORM_LINUX)
#include <Platform/OS/Linux/LinuxImGuiLayer.h>
#endif
#include <Nebula_pch.h>

namespace Nebula{

    Ref<ImGuiRenderer> ImGuiLayer::m_Renderer = nullptr;

    Ref<ImGuiRenderer> ImGuiRenderer::Create() {
        switch(RendererAPI::GetAPI()) {
            
            case RendererAPI::API::None:    LOG_ERR("RendererAPI::None is currently not supported!\n"); return nullptr; 
#ifdef NEB_GAPI_OPENGL
            case RendererAPI::API::OpenGL:  return CreateRef<GLImGuiRenderer>();
#endif
#ifdef NEB_GAPI_METAL
            case RendererAPI::API::Metal:   return CreateRef<MetalImGuiRenderer>();
#endif
            default: LOG_ERR("RendererAPI::None is currently not supported!\n"); return nullptr; 
        }
    }

    Ref<ImGuiLayer> ImGuiLayer::Create() {
        // If this is the first imgui layer, create a renderer
        if (!ImGuiLayer::m_Renderer) {
            ImGuiLayer::m_Renderer = ImGuiRenderer::Create();
        }
#if defined(NEB_PLATFORM_MACOS)
        return CreateRef<MacImGuiLayer>();
#elif defined(NEB_PLATFORM_WINDOWS)
        return CreateRef<WindowsImGuiLayer>();
#elif defined(NEB_PLATFORM_LINUX)
        return CreateRef<LinuxImGuiLayer>();
#else
        LOG_ERR("No OS was given! Cannot create the ImGui layer\n");
        return nullptr;
#endif
    }
}
