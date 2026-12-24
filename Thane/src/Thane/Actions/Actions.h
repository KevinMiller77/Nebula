#pragma once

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

        static void OnEvent(Event& event);
        static void Update(float ts);
        static void Reset();
    };
}
