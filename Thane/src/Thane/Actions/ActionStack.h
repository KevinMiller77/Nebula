#pragma once

#include <map>
#include <set>
#include <string>
#include <vector>

#include <Core/Ref.h>
#include <Math/Math.h>
#include "ActionEvent.h"
#include "ActionSet.h"

namespace Thane {
    class ActionStack {
    public:
        struct ActiveAction {
            Action Description;
            std::string SetName;

            std::set<InputCode> PressedWhileOn;
            InputCode::DeviceKind PressedBy = InputCode::DeviceKind::Keyboard;
            Vec2f Value = { 0.0f, 0.0f };
            Vec2f Direction = { 0.0f, 0.0f };

            bool IsGoingOn = false;
            bool HasTriggered = false;
            float HeldTime = 0.0f;
            float RepeatsFrom = 0.0f;
            float Repeats = 0.0f;

            float GetProgress() const;
        };

        void Push(const Ref<ActionSet>& set);
        void Pop(const Ref<ActionSet>& set);
        void Swap(const Ref<ActionSet>& from, const Ref<ActionSet>& to);

        void AddGroup(const void* owner, ActionBlocks blocks, const std::vector<Ref<ActionSet>>& sets);
        void RemoveGroup(const void* owner);
        void ReplaceGroup(const void* from, const void* to, ActionBlocks blocks, const std::vector<Ref<ActionSet>>& sets);

        void Block(const void* owner);
        void Unblock(const void* owner);

        void SetInput(const InputCode& input, Vec2f value, ActionMoment endedAs = ActionMoment::Stopped);
        void ReplaceLastAmount(const InputCode& input, Vec2f amount);
        void ReleaseInputs();
        void ReleaseKeysAndMouse();
        void CancelUnheldFrom(InputDevice device);

        void AddTime(float ts);
        bool CountNextByTime();
        void AddOngoing();

        std::vector<ActionEvent> TakeMoments();

        const ActiveAction* Find(const std::string& name) const;

    private:
        struct ActiveSet {
            Ref<ActionSet> Set;

            std::vector<ActiveAction> Actions;
            std::set<InputCode> Uses;

            const void* Owner = nullptr;
        };

        struct SetGroup {
            const void* Owner = nullptr;
            ActionBlocks Blocks = ActionBlocks::Nothing;
        };

        static ActiveSet Activate(const Ref<ActionSet>& set);
        size_t FindSet(const Ref<ActionSet>& set) const;
        size_t FindGroup(const void* owner) const;

        void InsertSets(size_t index, const void* owner, const std::vector<Ref<ActionSet>>& sets);
        size_t RemoveSetsOf(const void* owner);

        bool IsInputHiddenByGroup(const void* owner, const InputCode& input) const;

        bool IsInputHidden(size_t set, const InputCode& input) const;
        bool IsActionHidden(size_t set, const std::string& name) const;
        bool CanBePressed(size_t set, const Action& action) const;

        void Press(const InputCode& input);
        void LetGo(const InputCode& input);
        void ReleaseHiddenButtons();
        void RefreshValues(ActionMoment endedAs);
        void Cancel(ActiveSet& set);

        void Start(ActiveAction& action);
        void Trigger(ActiveAction& action);
        bool CountByTime(ActiveAction& action);
        bool Repeat(ActiveAction& action);
        void PressAgain(ActiveAction& action);
        void LetGo(ActiveAction& action, ActionMoment endedAs);
        void End(ActiveAction& action, ActionMoment endedAs);
        void AddMoment(const ActiveAction& action, ActionMoment moment);

        Vec2f GetInput(size_t set, const InputCode& input) const;
        Vec2f GetValue(size_t set, const ActiveAction& action) const;
        Vec2f CombineInputs(size_t set, const Action& action) const;

        std::vector<ActiveSet> m_SetsFromBottom;
        std::vector<SetGroup> m_GroupsFromBottom = { SetGroup() };
        std::set<const void*> m_Blockers;

        std::map<InputCode, Vec2f> m_HeldInputs;
        std::set<InputCode> m_PressedInputs;

        std::vector<ActionEvent> m_Moments;
        std::string m_LastChange;
    };
}
