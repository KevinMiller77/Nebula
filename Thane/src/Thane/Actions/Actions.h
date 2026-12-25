#pragma once

#include <functional>
#include <string>
#include <vector>

#include <Core/Ref.h>
#include <Events/Event.h>
#include <Events/Listener.h>
#include <Utils/GUID.h>
#include "ActionEvent.h"
#include "ActionSet.h"
#include "DeviceEvent.h"

namespace Thane {
    class Actions {
    public:
        static void Push(const Ref<ActionSet>& set);
        static void Pop(const Ref<ActionSet>& set);
        static void Swap(const Ref<ActionSet>& from, const Ref<ActionSet>& to);

        static void AddGroup(const void* owner, ActionBlocks blocks, const std::vector<Ref<ActionSet>>& sets);
        static void RemoveGroup(const void* owner);
        static void ReplaceGroup(const void* from, const void* to, ActionBlocks blocks, const std::vector<Ref<ActionSet>>& sets);

        static void Block(const void* owner);
        static void Unblock(const void* owner);

        [[nodiscard]] static Listener Listen(const std::vector<std::string>& names, ActionMoment moment, const std::function<void(const ActionEvent&)>& onMoment);

        static void Use(const std::vector<GUID>& sets);

        static void AddKnownNames(const Ref<ActionSet>& set);
        static std::vector<std::string> GetKnownNames();
        static bool IsKnown(const std::string& name);

        static bool WasStarted(const std::string& name);
        static bool WasTriggered(const std::string& name);
        static bool WasStopped(const std::string& name);
        static bool WasCanceled(const std::string& name);

        static bool IsHeld(const std::string& name);
        static float GetHeldTime(const std::string& name);
        static float GetProgress(const std::string& name);

        static Vec2f GetAxis2D(const std::string& name);
        static float GetAxis(const std::string& name);

        static std::vector<ActionInput> GetInputs(const std::string& name);

        static InputDevice GetDevice();
        static GamepadKind GetGamepadKind();

        static void SetFocus(bool hasFocus);
        static void SetMinimized(bool isMinimized);
        static void OnEvent(Event& event);
        static void Update(float ts);
        static void BeginStep();
        static void EndStep();
        static void Reset();
    };
}
