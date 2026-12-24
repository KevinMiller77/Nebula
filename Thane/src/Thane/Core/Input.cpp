#include "Application.h"
#include "Window.h"
#include "Input.h"

#include <Core/PlatformInfo.h>
#include <Events/KeyEvent.h>
#include <Events/MouseEvent.h>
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

        s_Input->m_HeldKeys.clear();
        s_Input->m_HeldMouseButtons.clear();
    }

    void Input::Update(Event& event) {
        if (s_Scripted)
            return;

        EventDispatcher dispatcher(event);

        dispatcher.Dispatch<KeyPressedEvent>([](KeyPressedEvent& pressed) {
            if (!pressed.IsHandled() && pressed.GetRepeatCount() == 0)
                InjectKey((KeyCode)pressed.GetKeyCode(), true);
            return false;
        });
        dispatcher.Dispatch<KeyReleasedEvent>([](KeyReleasedEvent& released) {
            InjectKey((KeyCode)released.GetKeyCode(), false);
            return false;
        });

        dispatcher.Dispatch<MouseButtonPressedEvent>([](MouseButtonPressedEvent& pressed) {
            if (!pressed.IsHandled())
                InjectMouseButton(pressed.getButton(), true);
            return false;
        });
        dispatcher.Dispatch<MouseButtonReleasedEvent>([](MouseButtonReleasedEvent& released) {
            InjectMouseButton(released.getButton(), false);
            return false;
        });
    }

    void Input::InjectKey(KeyCode key, bool pressed) {
        if (pressed)
            s_Input->m_HeldKeys.insert(key);
        else
            s_Input->m_HeldKeys.erase(key);
    }

    void Input::InjectMouseButton(MouseCode button, bool pressed) {
        if (pressed)
            s_Input->m_HeldMouseButtons.insert(button);
        else
            s_Input->m_HeldMouseButtons.erase(button);
    }

    void Input::InjectMousePos(Vec2f pos) {
        s_ScriptedMousePos = pos;
    }
}
