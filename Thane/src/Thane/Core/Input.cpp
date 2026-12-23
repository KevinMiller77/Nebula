#include "Application.h"
#include "Window.h"
#include "Input.h"

#include <Core/PlatformInfo.h>
#if defined(THN_PLATFORM_MACOS)
#include <Platform/OS/MacOS/MacInput.h>
#elif defined(THN_PLATFORM_WINDOWS)
#include <Platform/OS/Windows/WindowsInput.h>
#elif defined(THN_PLATFORM_LINUX)
#include <Platform/OS/Linux/LinuxInput.h>
#endif

namespace Thane {
    
    Ref<Input> Input::s_Input = nullptr;
    bool Input::s_Scripted = false;
    Vec2f Input::s_ScriptedMousePos = Vec2f(0, 0);

    Ref<Input> CreateInput() {
#if defined(THN_PLATFORM_MACOS)
        return CreateRef<MacInput>();
#elif defined(THN_PLATFORM_WINDOWS)
        return CreateRef<WindowsInput>();
#elif defined(THN_PLATFORM_LINUX)
        return CreateRef<LinuxInput>();
#else
        LOG_ERR("[Input] No OS was given! Cannot create input subsystem\n");
        return nullptr;
#endif
    }

    void Input::Init() {
        s_Input = CreateInput();
    }

    void Input::SetScripted(bool scripted) {
        s_Scripted = scripted;

        for (auto& [key, pressed] : s_Input->keys)
            pressed = false;
        for (auto& [button, pressed] : s_Input->mouseButtons)
            pressed = false;
    }

    void Input::InjectKey(KeyCode key, bool pressed) {
        s_Input->keys[key] = pressed;
    }

    void Input::InjectMouseButton(MouseCode button, bool pressed) {
        s_Input->mouseButtons[button] = pressed;
    }

    void Input::InjectMousePos(Vec2f pos) {
        s_ScriptedMousePos = pos;
    }
}
