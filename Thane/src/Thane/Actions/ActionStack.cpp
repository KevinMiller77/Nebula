#include "ActionStack.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <utility>

#include <Core/InputSettings.h>
#include <Core/ThaneCommon.h>
#include <Debugging/DebugVariables.h>
#include <Utils/EnumNames.h>
#include <Utils/Logging.h>

namespace Thane {
    static const Vec2f s_Zero = { 0.0f, 0.0f };
    static const Vec2f s_Pressed = { 1.0f, 0.0f };

    LogStr( SetChange,  "a change of sets" );
    LogStr( Block,      "all actions being blocked or not" );
    LogStr( ReleaseAll, "losing the focus" );
    LogStr( Time,       "the time" );

    static const EnumNames<ActionMoment> s_MomentNames = {
        THN_NAME(ActionMoment, Started), THN_NAME(ActionMoment, Ongoing), THN_NAME(ActionMoment, Triggered),
        THN_NAME(ActionMoment, Stopped), THN_NAME(ActionMoment, Canceled)
    };

    static bool IsLogging() {
        static const bool isLogging = std::getenv(DebugVariables::Actions) != nullptr;
        return isLogging;
    }

    void ActionStack::Push(const Ref<ActionSet>& set) {
        m_LastChange = LogStr::SetChange;

        const void* owner = m_GroupsFromBottom.back().Owner;
        size_t index = FindSet(set);
        if (index < m_SetsFromBottom.size() && m_SetsFromBottom[index].Owner == owner) {
            LOG_WRN("[Actions] The set %s is already on. It moves to the top\n", set->GetCodeName().c_str());
            std::rotate(m_SetsFromBottom.begin() + index, m_SetsFromBottom.begin() + index + 1, m_SetsFromBottom.end());
        } else {
            InsertSets(m_SetsFromBottom.size(), owner, { set });
        }

        ReleaseHiddenButtons();
        RefreshValues(ActionMoment::Canceled);
    }

    void ActionStack::Pop(const Ref<ActionSet>& set) {
        m_LastChange = LogStr::SetChange;

        size_t index = FindSet(set);
        if (index == m_SetsFromBottom.size()) {
            LOG_WRN("[Actions] The set %s isn't on, so it can't be turned off\n", set->GetCodeName().c_str());
            return;
        }

        Cancel(m_SetsFromBottom[index]);
        m_SetsFromBottom.erase(m_SetsFromBottom.begin() + index);
        RefreshValues(ActionMoment::Canceled);
    }

    void ActionStack::Swap(const Ref<ActionSet>& from, const Ref<ActionSet>& to) {
        m_LastChange = LogStr::SetChange;

        size_t index = FindSet(from);
        size_t other = FindSet(to);
        bool isOtherOn = other < m_SetsFromBottom.size() && index < m_SetsFromBottom.size() && m_SetsFromBottom[other].Owner == m_SetsFromBottom[index].Owner;
        if (index == m_SetsFromBottom.size() || isOtherOn) {
            LOG_ERR("[Actions] Can't swap %s for %s. The first must be on, and the second off\n", from->GetCodeName().c_str(), to->GetCodeName().c_str());
            return;
        }

        const void* owner = m_SetsFromBottom[index].Owner;
        Cancel(m_SetsFromBottom[index]);
        m_SetsFromBottom.erase(m_SetsFromBottom.begin() + index);
        InsertSets(index, owner, { to });

        ReleaseHiddenButtons();
        RefreshValues(ActionMoment::Canceled);
    }

    void ActionStack::InsertSets(size_t index, const void* owner, const std::vector<Ref<ActionSet>>& sets) {
        for (const Ref<ActionSet>& set : sets) {
            ActiveSet active = Activate(set);
            active.Owner = owner;
            m_SetsFromBottom.insert(m_SetsFromBottom.begin() + index++, active);
        }
    }

    // Returns the place where they were
    size_t ActionStack::RemoveSetsOf(const void* owner) {
        size_t lowerGroups = FindGroup(owner);
        auto first = std::find_if(m_SetsFromBottom.begin(), m_SetsFromBottom.end(), [&](const ActiveSet& set) { return FindGroup(set.Owner) >= lowerGroups; });
        auto last = std::find_if(first, m_SetsFromBottom.end(), [&](const ActiveSet& set) { return set.Owner != owner; });
        for (auto set = first; set != last; ++set)
            Cancel(*set);

        return m_SetsFromBottom.erase(first, last) - m_SetsFromBottom.begin();
    }

    void ActionStack::AddGroup(const void* owner, ActionBlocks blocks, const std::vector<Ref<ActionSet>>& sets) {
        m_LastChange = LogStr::SetChange;

        m_GroupsFromBottom.push_back({ owner, blocks });
        InsertSets(m_SetsFromBottom.size(), owner, sets);

        ReleaseHiddenButtons();
        RefreshValues(ActionMoment::Canceled);
    }

    void ActionStack::RemoveGroup(const void* owner) {
        size_t group = FindGroup(owner);
        if (group == m_GroupsFromBottom.size())
            return;

        m_LastChange = LogStr::SetChange;

        RemoveSetsOf(owner);
        m_GroupsFromBottom.erase(m_GroupsFromBottom.begin() + group);
        RefreshValues(ActionMoment::Canceled);
    }

    void ActionStack::ReplaceGroup(const void* from, const void* to, ActionBlocks blocks, const std::vector<Ref<ActionSet>>& sets) {
        size_t group = FindGroup(from);
        if (group == m_GroupsFromBottom.size())
            return;

        m_LastChange = LogStr::SetChange;

        size_t index = RemoveSetsOf(from);
        m_GroupsFromBottom[group] = { to, blocks };
        InsertSets(index, to, sets);

        ReleaseHiddenButtons();
        RefreshValues(ActionMoment::Canceled);
    }

    // As if a set that blocks everything lay over all others, also over those that are pushed later
    void ActionStack::Block(const void* owner) {
        m_LastChange = LogStr::Block;
        m_Blockers.insert(owner);

        ReleaseHiddenButtons();
        RefreshValues(ActionMoment::Canceled);
    }

    // Actions count again when every owner has taken back its block
    void ActionStack::Unblock(const void* owner) {
        m_LastChange = LogStr::Block;
        m_Blockers.erase(owner);

        RefreshValues(ActionMoment::Canceled);
    }

    void ActionStack::SetInput(const InputCode& input, Vec2f value, ActionMoment endedAs) {
        m_LastChange = input.GetName();

        if (value != s_Zero)
            m_HeldInputs[input] = value;
        else if (m_HeldInputs.erase(input) == 0)
            return;

        bool wasPressed = m_PressedInputs.count(input) > 0;
        bool isPressed = InputSettings::GetCurrent().GetPressPoint(input).IsPressed(value.Magnitude(), wasPressed);

        if (isPressed && !wasPressed)
            Press(input);
        else if (wasPressed && !isPressed)
            LetGo(input);

        RefreshValues(endedAs);
    }

    void ActionStack::ReplaceLastAmount(const InputCode& input, Vec2f amount) {
        if (amount == s_Zero)
            SetInput(input, amount);
        else
            m_HeldInputs[input] = amount;
    }

    void ActionStack::ReleaseInputs() {
        m_LastChange = LogStr::ReleaseAll;

        m_HeldInputs.clear();
        m_PressedInputs.clear();
        for (ActiveSet& set : m_SetsFromBottom)
            Cancel(set);
    }

    void ActionStack::ReleaseKeysAndMouse() {
        m_LastChange = LogStr::ReleaseAll;

        for (auto held = m_HeldInputs.begin(); held != m_HeldInputs.end();) {
            if (held->first.Device == InputCode::DeviceKind::Gamepad) {
                held++;
                continue;
            }

            LetGo(held->first);
            held = m_HeldInputs.erase(held);
        }

        RefreshValues(ActionMoment::Canceled);
        CancelUnheldFrom(InputDevice::KeyboardAndMouse);
    }

    // A Toggle, or a DoubleTap that waits for its second press
    void ActionStack::CancelUnheldFrom(InputDevice device) {
        for (ActiveSet& set : m_SetsFromBottom) {
            for (ActiveAction& action : set.Actions) {
                bool isFromGamepad = action.PressedBy == InputCode::DeviceKind::Gamepad;
                if (action.Value == s_Zero && isFromGamepad == (device == InputDevice::Gamepad))
                    End(action, ActionMoment::Canceled);
            }
        }
    }

    void ActionStack::AddTime(float ts) {
        for (ActiveSet& set : m_SetsFromBottom) {
            for (ActiveAction& action : set.Actions)
                action.HeldTime += ts;
        }
    }

    bool ActionStack::CountNextByTime() {
        m_LastChange = LogStr::Time;

        for (ActiveSet& set : m_SetsFromBottom) {
            for (ActiveAction& action : set.Actions) {
                if (CountByTime(action))
                    return true;
            }
        }

        return false;
    }

    void ActionStack::AddOngoing() {
        for (const ActiveSet& set : m_SetsFromBottom) {
            for (const ActiveAction& action : set.Actions) {
                if (action.IsGoingOn)
                    AddMoment(action, ActionMoment::Ongoing);
            }
        }
    }

    std::vector<ActionEvent> ActionStack::TakeMoments() {
        return std::exchange(m_Moments, {});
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

    static std::set<InputCode> GetInputsThatMoveTogether(const InputCode& input) {
        static const std::set<InputCode> s_Groups[] = {
            { MouseCode::Wheel, MouseCode::WheelUp, MouseCode::WheelDown },
            { GamepadCode::LeftStick, GamepadCode::LeftStickX, GamepadCode::LeftStickY },
            { GamepadCode::RightStick, GamepadCode::RightStickX, GamepadCode::RightStickY },
            { GamepadCode::DPad, GamepadCode::DPadUp, GamepadCode::DPadDown, GamepadCode::DPadLeft, GamepadCode::DPadRight }
        };

        for (const std::set<InputCode>& group : s_Groups) {
            if (group.count(input) > 0)
                return group;
        }

        return { input };
    }

    ActionStack::ActiveSet ActionStack::Activate(const Ref<ActionSet>& set) {
        ActiveSet active { set };
        for (Action action : set->GetActions()) {
            std::vector<ActionInput>& inputs = action.Inputs;
            inputs.erase(std::remove_if(inputs.begin(), inputs.end(), [&](const ActionInput& input) { return !input.Fits(action.Kind); }), inputs.end());

            if (!action.When.FitsKind(action.Kind) || !action.When.HasNeededTime())
                action.When = {};

            for (const ActionInput& input : inputs) {
                for (const InputCode& code : input.Codes) {
                    std::set<InputCode> together = GetInputsThatMoveTogether(code);
                    active.Uses.insert(together.begin(), together.end());
                }
            }

            active.Actions.push_back({ action, set->GetCodeName() });
        }

        return active;
    }

    // The highest one, because two groups can have the same set
    size_t ActionStack::FindSet(const Ref<ActionSet>& set) const {
        auto found = std::find_if(m_SetsFromBottom.rbegin(), m_SetsFromBottom.rend(), [&](const ActiveSet& active) { return active.Set == set; });
        return found != m_SetsFromBottom.rend() ? m_SetsFromBottom.rend() - found - 1 : m_SetsFromBottom.size();
    }

    size_t ActionStack::FindGroup(const void* owner) const {
        auto found = std::find_if(m_GroupsFromBottom.begin(), m_GroupsFromBottom.end(), [&](const SetGroup& group) { return group.Owner == owner; });
        return found - m_GroupsFromBottom.begin();
    }

    bool ActionStack::IsInputHiddenByGroup(const void* owner, const InputCode& input) const {
        return std::any_of(m_GroupsFromBottom.begin() + FindGroup(owner) + 1, m_GroupsFromBottom.end(), [&](const SetGroup& above) {
            return above.Blocks == ActionBlocks::Everything || (above.Blocks == ActionBlocks::SameInputs &&
                   std::any_of(m_SetsFromBottom.begin(), m_SetsFromBottom.end(), [&](const ActiveSet& set) { return set.Owner == above.Owner && set.Uses.count(input) > 0; }));
        });
    }

    bool ActionStack::IsInputHidden(size_t set, const InputCode& input) const {
        if (!m_Blockers.empty() || IsInputHiddenByGroup(m_SetsFromBottom[set].Owner, input))
            return true;

        return std::any_of(m_SetsFromBottom.begin() + set + 1, m_SetsFromBottom.end(), [&](const ActiveSet& above) {
            ActionBlocks blocks = above.Set->GetBlocks();
            return blocks == ActionBlocks::Everything || (blocks == ActionBlocks::SameInputs && above.Uses.count(input) > 0);
        });
    }

    bool ActionStack::IsActionHidden(size_t set, const std::string& name) const {
        return std::any_of(m_SetsFromBottom.begin() + set + 1, m_SetsFromBottom.end(), [&](const ActiveSet& above) {
            return std::any_of(above.Actions.begin(), above.Actions.end(), [&](const ActiveAction& action) { return action.Description.Name == name; });
        });
    }

    bool ActionStack::CanBePressed(size_t set, const Action& action) const {
        return !IsActionHidden(set, action.Name) &&
               std::any_of(action.Inputs.begin(), action.Inputs.end(), [&](const ActionInput& input) { return !IsInputHidden(set, input.Codes.front()); });
    }

    void ActionStack::Press(const InputCode& input) {
        m_PressedInputs.insert(input);

        for (size_t set = 0; set < m_SetsFromBottom.size(); set++) {
            if (IsInputHidden(set, input))
                continue;

            for (ActiveAction& action : m_SetsFromBottom[set].Actions) {
                for (const ActionInput& wanted : action.Description.Inputs) {
                    bool isWanted = wanted.Codes.front() == input && !IsActionHidden(set, action.Description.Name);
                    if (!isWanted)
                        continue;

                    if (action.PressedWhileOn.empty())
                        action.PressedBy = input.Device;

                    action.PressedWhileOn.insert(input);
                }
            }
        }
    }

    void ActionStack::LetGo(const InputCode& input) {
        m_PressedInputs.erase(input);

        for (ActiveSet& set : m_SetsFromBottom) {
            for (ActiveAction& action : set.Actions)
                action.PressedWhileOn.erase(input);
        }
    }

    void ActionStack::ReleaseHiddenButtons() {
        for (size_t set = 0; set < m_SetsFromBottom.size(); set++) {
            for (ActiveAction& action : m_SetsFromBottom[set].Actions) {
                bool isHidden = IsActionHidden(set, action.Description.Name);

                for (auto input = action.PressedWhileOn.begin(); input != action.PressedWhileOn.end();)
                    input = isHidden || IsInputHidden(set, *input) ? action.PressedWhileOn.erase(input) : std::next(input);
            }
        }
    }

    // -1, 0 or 1 on each axis. A direction is kept until the value falls below AxisSide's LetGoBelow, so a shaking stick keeps it.
    static Vec2f ParseDirection(Vec2f value, Vec2f before) {
        auto parseAxis = [](float amount, float sideBefore) {
            bool wasOnSide = amount * sideBefore > 0.0f;
            return InputSettings::GetCurrent().AxisSide.IsPressed(std::abs(amount), wasOnSide) ? std::copysign(1.0f, amount) : 0.0f;
        };

        return { parseAxis(value.X, before.X), parseAxis(value.Y, before.Y) };
    }

    static bool TurnsToNewDirection(Vec2f before, Vec2f now) {
        return before != s_Zero && ((now.X != 0.0f && now.X != before.X) || (now.Y != 0.0f && now.Y != before.Y));
    }

    void ActionStack::RefreshValues(ActionMoment endedAs) {
        std::vector<ActiveAction*> pressed;

        for (size_t set = 0; set < m_SetsFromBottom.size(); set++) {
            for (ActiveAction& action : m_SetsFromBottom[set].Actions) {
                Vec2f value = GetValue(set, action);
                Vec2f directionBefore = std::exchange(action.Direction, ParseDirection(value, action.Direction));

                bool wasHeld = std::exchange(action.Value, value) != s_Zero;
                bool isHeld = action.Value != s_Zero;
                bool isRepeatedAnew = action.Description.When.Rule == ActionRule::Repeat && TurnsToNewDirection(directionBefore, action.Direction);

                if (wasHeld && !isHeld)
                    LetGo(action, endedAs);
                else if (isHeld && (!wasHeld || isRepeatedAnew))
                    pressed.push_back(&action);
                else if (action.IsGoingOn && !isHeld && !CanBePressed(set, action.Description))
                    End(action, ActionMoment::Canceled);
            }
        }

        for (ActiveAction* action : pressed) {
            if (action->IsGoingOn)
                PressAgain(*action);
            else
                Start(*action);
        }
    }

    void ActionStack::Cancel(ActiveSet& set) {
        for (ActiveAction& action : set.Actions) {
            action.PressedWhileOn.clear();
            action.Value = s_Zero;
            End(action, ActionMoment::Canceled);
        }
    }

    void ActionStack::Start(ActiveAction& action) {
        action.IsGoingOn = true;
        action.HasTriggered = false;
        action.HeldTime = 0.0f;
        action.RepeatsFrom = 0.0f;
        action.Repeats = 0.0f;
        AddMoment(action, ActionMoment::Started);

        if (action.Description.When.CountsAtOnce())
            Trigger(action);
    }

    void ActionStack::Trigger(ActiveAction& action) {
        action.HasTriggered = true;
        AddMoment(action, ActionMoment::Triggered);
    }

    bool ActionStack::CountByTime(ActiveAction& action) {
        const ActionWhen& when = action.Description.When;
        if (when.Rule == ActionRule::Repeat)
            return Repeat(action);
        if (!action.IsGoingOn || action.HasTriggered || action.HeldTime < when.Seconds)
            return false;

        if (when.Rule == ActionRule::Hold)
            Trigger(action);
        else
            End(action, ActionMoment::Canceled);

        return true;
    }

    bool ActionStack::Repeat(ActiveAction& action) {
        const ActionWhen& when = action.Description.When;
        float sinceDelay = action.HeldTime - action.RepeatsFrom - when.Seconds;
        float repeats = std::floor(sinceDelay / when.Every) + 1.0f;
        if (!action.IsGoingOn || repeats <= action.Repeats)
            return false;

        action.Repeats = repeats;
        Trigger(action);
        return true;
    }

    void ActionStack::PressAgain(ActiveAction& action) {
        if (action.Description.When.Rule == ActionRule::Toggle) {
            End(action, ActionMoment::Stopped);
            return;
        }

        action.RepeatsFrom = action.HeldTime;
        action.Repeats = 0.0f;
        Trigger(action);
    }

    void ActionStack::LetGo(ActiveAction& action, ActionMoment endedAs) {
        ActionRule rule = action.Description.When.Rule;
        bool isLetGoByPlayer = endedAs == ActionMoment::Stopped;

        bool waitsForSecondPress = rule == ActionRule::DoubleTap && !action.HasTriggered;
        if ((waitsForSecondPress || rule == ActionRule::Toggle) && isLetGoByPlayer)
            return;

        if (rule == ActionRule::Tap && action.IsGoingOn && isLetGoByPlayer)
            Trigger(action);

        End(action, endedAs);
    }

    void ActionStack::End(ActiveAction& action, ActionMoment endedAs) {
        if (std::exchange(action.IsGoingOn, false))
            AddMoment(action, action.HasTriggered ? endedAs : ActionMoment::Canceled);
    }

    float ActionStack::ActiveAction::GetProgress() const {
        if (HasTriggered)
            return 1.0f;

        return Description.When.Rule == ActionRule::Hold ? std::min(HeldTime / Description.When.Seconds, 1.0f) : 0.0f;
    }

    void ActionStack::AddMoment(const ActiveAction& action, ActionMoment moment) {
        if (IsLogging() && moment != ActionMoment::Ongoing)
            LOG_INF("[Actions] %s in %s: %s, because of %s\n", action.Description.Name.c_str(), action.SetName.c_str(), s_MomentNames.at(moment).c_str(), m_LastChange.c_str());

        m_Moments.push_back({ action.Description.Name, moment, action.Value, action.Value.X, action.HeldTime, action.GetProgress() });
    }

    Vec2f ActionStack::GetInput(size_t set, const InputCode& input) const {
        auto held = m_HeldInputs.find(input);
        return held == m_HeldInputs.end() || IsInputHidden(set, input) ? s_Zero : held->second;
    }

    Vec2f ActionStack::GetValue(size_t set, const ActiveAction& action) const {
        if (IsActionHidden(set, action.Description.Name))
            return s_Zero;

        if (action.Description.Kind == ActionKind::Button)
            return action.PressedWhileOn.empty() ? s_Zero : s_Pressed;

        return CombineInputs(set, action.Description);
    }

    Vec2f ActionStack::CombineInputs(size_t set, const Action& action) const {
        Vec2f keys = s_Zero;
        Vec2f stick = s_Zero;

        for (const ActionInput& input : action.Inputs) {
            auto getAmount = [&](size_t code) { return GetInput(set, input.Codes[code]).X; };

            if (input.IsFourWay())
                keys += Vec2f(getAmount(3) - getAmount(2), getAmount(0) - getAmount(1));
            else if (input.IsPair())
                keys += Vec2f(getAmount(1) - getAmount(0), 0.0f);
            else if (Vec2f value = GetInput(set, input.Codes.front()); value.Magnitude() > stick.Magnitude())
                stick = value;
        }

        keys = { std::clamp(keys.X, -1.0f, 1.0f), std::clamp(keys.Y, -1.0f, 1.0f) };
        if (keys.Magnitude() > 1.0f)
            keys = Vec2f::Normalize(keys);

        return stick.Magnitude() > keys.Magnitude() ? stick : keys;
    }
}
