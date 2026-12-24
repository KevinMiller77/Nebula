#pragma once

#include <set>
#include <Math/Math.h>

#include <Core/PlatformInfo.h>
#include <Core/Ref.h>

#include <Events/Event.h>
#include <Events/InputCodes.h>

namespace Thane{
    class Input
    {
        std::set<KeyCode> m_HeldKeys;
        std::set<MouseCode> m_HeldMouseButtons;

    public:
        static void Init();       

        inline static bool IsKeyPressedAsync(KeyCode key) { return s_Scripted ? s_Input->IsKeyPressedInt(key) : s_Input->IsKeyPressedAsyncInt(key); }
        inline static bool IsMouseButtonPressedAsync(MouseCode key) { return s_Scripted ? s_Input->IsMouseButtonPressedInt(key) : s_Input->IsMouseButtonPressedAsyncInt(key); }

        inline static bool IsKeyPressed(KeyCode key) {return s_Input->IsKeyPressedInt(key); }
        inline static bool IsMouseButtonPressed(MouseCode key) { return s_Input->IsMouseButtonPressedInt(key); }

        // After the layers. A press that one of them took doesn't count as held
        static void Update(Event& event);

        static const std::set<KeyCode>& GetHeldKeys() { return s_Input->m_HeldKeys; }
        static const std::set<MouseCode>& GetHeldMouseButtons() { return s_Input->m_HeldMouseButtons; }

        inline static Vec2f GetMousePos() { return s_Scripted ? s_ScriptedMousePos : s_Input->GetMousePosInt(); }
        inline static void SetMousePos(Vec2f newPos) { if (!s_Scripted) s_Input->SetMousePosInt(newPos); }

        // While scripted, the functions above ignore the OS and only Inject* changes the state
        static void SetScripted(bool scripted);
        inline static bool IsScripted() { return s_Scripted; }

        static void InjectKey(KeyCode key, bool pressed);
        static void InjectMouseButton(MouseCode button, bool pressed);
        static void InjectMousePos(Vec2f pos);


        bool IsKeyPressedInt(KeyCode key)               { return m_HeldKeys.count(key) > 0; }
        bool IsMouseButtonPressedInt(MouseCode key)     { return m_HeldMouseButtons.count(key) > 0; }

    protected:
        virtual bool IsKeyPressedAsyncInt(KeyCode key) = 0;
        virtual bool IsMouseButtonPressedAsyncInt(MouseCode key) = 0;
        virtual Vec2f GetMousePosInt() = 0;
        virtual void SetMousePosInt(Vec2f newPos) = 0;

    private:
        static Ref<Input> s_Input;
        static bool s_Scripted;
        static Vec2f s_ScriptedMousePos;

    };
}
