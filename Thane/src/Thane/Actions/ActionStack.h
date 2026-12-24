#pragma once

#include <map>
#include <set>
#include <string>
#include <vector>

#include <Core/Ref.h>
#include <Math/Math.h>
#include "ActionSet.h"

namespace Thane {
    class ActionStack {
    public:
        struct ActiveAction {
            Action Description;

            std::set<InputCode> PressedWhileOn;
            Vec2f Value = { 0.0f, 0.0f };
        };

        void Push(const Ref<ActionSet>& set);
        void Pop(const Ref<ActionSet>& set);

        void SetInput(const InputCode& input, Vec2f value);
        void ReleaseInputs();

        const ActiveAction* Find(const std::string& name) const;

    private:
        struct ActiveSet {
            Ref<ActionSet> Set;

            std::vector<ActiveAction> Actions;
        };

        static ActiveSet Activate(const Ref<ActionSet>& set);
        size_t FindSet(const Ref<ActionSet>& set) const;

        void Press(const InputCode& input);
        void RefreshValues();

        Vec2f GetInput(const InputCode& input) const;
        Vec2f GetValue(const ActiveAction& action) const;
        Vec2f CombineInputs(const Action& action) const;

        std::vector<ActiveSet> m_SetsFromBottom;
        std::map<InputCode, Vec2f> m_HeldInputs;
    };
}
