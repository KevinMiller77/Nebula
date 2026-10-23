#include "Application.h"
#include "Window.h"
#include "Input.h"

#include <Core/PlatformInfo.h>
#if defined(NEB_PLATFORM_MACOS)
#include <Platform/OS/MacOS/MacInput.h>
#elif defined(NEB_PLATFORM_WINDOWS)
#include <Platform/OS/Windows/WindowsInput.h>
#elif defined(NEB_PLATFORM_LINUX)
#include <Platform/OS/Linux/LinuxInput.h>
#endif

namespace Nebula {
    
    Ref<Input> Input::s_Input = nullptr;

    Ref<Input> CreateInput() {
#if defined(NEB_PLATFORM_MACOS)
        return CreateRef<MacInput>();
#elif defined(NEB_PLATFORM_WINDOWS)
        return CreateRef<WindowsInput>();
#elif defined(NEB_PLATFORM_LINUX)
        return CreateRef<LinuxInput>();
#else
        LOG_ERR("No OS was given! Cannot create input subsystem\n");
        return nullptr;
#endif
    }

    void Input::Init() {
        s_Input = CreateInput();
    }
}
