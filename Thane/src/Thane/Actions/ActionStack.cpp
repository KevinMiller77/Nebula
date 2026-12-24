#include "ActionStack.h"

#include <algorithm>

#include <Utils/Logging.h>

namespace Thane {
    static const Vec2f s_Zero = { 0.0f, 0.0f };
    static const Vec2f s_Pressed = { 1.0f, 0.0f };

    void ActionStack::Push(const Ref<ActionSet>& set) {
        size_t index = FindSet(set);
        if (index < m_SetsFromBottom.size()) {
            LOG_WRN("[Actions] The set %s is already on. It moves to the top\n", set->GetCodeName().c_str());
            std::rotate(m_SetsFromBottom.begin() + index, m_SetsFromBottom.begin() + index + 1, m_SetsFromBottom.end());
        } else {
            m_SetsFromBottom.push_back(Activate(set));
        }

        RefreshValues();
    }

    void ActionStack::Pop(const Ref<ActionSet>& set) {
        size_t index = FindSet(set);
        if (index == m_SetsFromBottom.size()) {
            LOG_WRN("[Actions] The set %s isn't on, so it can't be turned off\n", set->GetCodeName().c_str());
            return;
        }

        m_SetsFromBottom.erase(m_SetsFromBottom.begin() + index);
        RefreshValues();
    }

    void ActionStack::SetInput(const InputCode& input, Vec2f value) {
        if (value == s_Zero) {
            m_HeldInputs.erase(input);
            for (ActiveSet& set : m_SetsFromBottom) {
                for (ActiveAction& action : set.Actions)
                    action.PressedWhileOn.erase(input);
            }
        } else if (m_HeldInputs.insert_or_assign(input, value).second) {
            Press(input);
        }

        RefreshValues();
    }

    void ActionStack::ReleaseInputs() {
        m_HeldInputs.clear();
        for (ActiveSet& set : m_SetsFromBottom) {
            for (ActiveAction& action : set.Actions)
                action.PressedWhileOn.clear();
        }

        RefreshValues();
    }

    const ActionStack::ActiveAction* ActionStack::Find(const std::string& name) const {
        for (auto set = m_SetsFromBottom.rbegin(); set != m_SetsFromBottom.rend(); ++set) {
            for (const ActiveAction& action : set->Actions) {
                if (action.Description.Name == name)
                    return &action;
            }
        }

        return nullptr;
    }

    ActionStack::ActiveSet ActionStack::Activate(const Ref<ActionSet>& set) {
        ActiveSet active { set };
        for (Action action : set->GetActions()) {
            std::vector<ActionInput>& inputs = action.Inputs;
            inputs.erase(std::remove_if(inputs.begin(), inputs.end(), [&](const ActionInput& input) { return !input.Fits(action.Kind); }), inputs.end());

            active.Actions.push_back({ action });
        }

        return active;
    }

    size_t ActionStack::FindSet(const Ref<ActionSet>& set) const {
        auto found = std::find_if(m_SetsFromBottom.begin(), m_SetsFromBottom.end(), [&](const ActiveSet& active) { return active.Set == set; });
        return found - m_SetsFromBottom.begin();
    }

    void ActionStack::Press(const InputCode& input) {
        for (ActiveSet& set : m_SetsFromBottom) {
            for (ActiveAction& action : set.Actions) {
                for (const ActionInput& wanted : action.Description.Inputs) {
                    if (wanted.Codes.front() == input)
                        action.PressedWhileOn.insert(input);
                }
            }
        }
    }

    void ActionStack::RefreshValues() {
        for (ActiveSet& set : m_SetsFromBottom) {
            for (ActiveAction& action : set.Actions)
                action.Value = GetValue(action);
        }
    }

    Vec2f ActionStack::GetInput(const InputCode& input) const {
        auto held = m_HeldInputs.find(input);
        return held == m_HeldInputs.end() ? s_Zero : held->second;
    }

    Vec2f ActionStack::GetValue(const ActiveAction& action) const {
        if (action.Description.Kind == ActionKind::Button)
            return action.PressedWhileOn.empty() ? s_Zero : s_Pressed;

        return CombineInputs(action.Description);
    }

    Vec2f ActionStack::CombineInputs(const Action& action) const {
        Vec2f keys = s_Zero;
        Vec2f stick = s_Zero;

        for (const ActionInput& input : action.Inputs) {
            auto isDown = [&](size_t code) { return GetInput(input.Codes[code]) == s_Zero ? 0.0f : 1.0f; };

            if (input.IsFourWay())
                keys += Vec2f(isDown(3) - isDown(2), isDown(0) - isDown(1));
            else if (input.IsPair())
                keys += Vec2f(isDown(1) - isDown(0), 0.0f);
            else if (Vec2f value = GetInput(input.Codes.front()); value.Magnitude() > stick.Magnitude())
                stick = value;
        }

        keys = { std::clamp(keys.X, -1.0f, 1.0f), std::clamp(keys.Y, -1.0f, 1.0f) };

        Vec2f value = stick.Magnitude() > keys.Magnitude() ? stick : keys;
        return value.Magnitude() > 1.0f ? Vec2f::Normalize(value) : value;
    }
}
