#pragma once

#include <string>

#include <Core/Ref.h>
#include <Events/Event.h>
#include "ActionEvent.h"
#include "ActionSet.h"

namespace Thane {
    class Actions {
    public:
        static void Push(const Ref<ActionSet>& set);
        static void Pop(const Ref<ActionSet>& set);
        static void Swap(const Ref<ActionSet>& from, const Ref<ActionSet>& to);

        static void AddKnownNames(const Ref<ActionSet>& set);

        static bool WasStarted(const std::string& name);
        static bool WasTriggered(const std::string& name);
        static bool WasStopped(const std::string& name);
        static bool WasCanceled(const std::string& name);

        static bool IsHeld(const std::string& name);
        static float GetHeldTime(const std::string& name);

        static Vec2f GetAxis2D(const std::string& name);
        static float GetAxis(const std::string& name);

        static void OnEvent(Event& event);
        static void Update(float ts);
        static void BeginStep();
        static void EndStep();
        static void Reset();
    };
}
