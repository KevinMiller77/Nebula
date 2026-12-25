#include "Actions.h"

#include <algorithm>
#include <cmath>
#include <functional>
#include <iterator>
#include <map>
#include <optional>
#include <set>
#include <utility>
#include <vector>

#include <Asset/AssetManager.h>
#include <Core/Input.h>
#include <Core/InputSettings.h>
#include <Events/Events.h>
#include <Events/GamepadEvent.h>
#include <Events/KeyEvent.h>
#include <Events/MouseEvent.h>
#include <Utils/Logging.h>
#include <Utils/StringOps.h>
#include "ActionStack.h"

namespace Thane {
    static constexpr int s_MaxSetChangeRounds = 32;

    static const Vec2f s_Rest = { 0.0f, 0.0f };

    struct ActionState {
        ActionStack Stack;

        std::vector<std::function<void()>> SetChanges;
        std::vector<std::function<void()>> InputChanges;

        std::set<std::pair<std::string, ActionMoment>> FrameMoments;
        std::set<std::pair<std::string, ActionMoment>> StepMoments;
        bool IsInStep = false;

        std::map<std::string, Action> KnownActions;
        std::set<std::string> UncheckedNames;

        std::set<std::string> WrongNames;
        std::set<std::string> WrongKinds;
        std::set<std::string> MixedKinds;

        std::map<GamepadCode, std::map<int, Vec2f>> GamepadInputs;
        std::set<std::pair<int, GamepadCode>> WaitingForRest;
        std::set<std::pair<int, GamepadCode>> Pushed;
        std::map<int, GamepadKind> GamepadKinds;

        DeviceChanged InUse;
        DeviceChanged NextInUse;

        float Wheel = 0.0f;
        float WheelNotches = 0.0f;

        bool HasFocus = true;
        bool IsMinimized = false;
        bool IsGamepadHeard = true;

        std::optional<Vec2f> MousePosition;
        Vec2f MouseMove = { 0.0f, 0.0f };
    };

    static ActionState s_State;

    static void ChangeSets(bool hasSets, const std::function<void()>& change) {
        if (hasSets)
            s_State.SetChanges.push_back(change);
        else
            LOG_ERR("[Actions] Can't turn a set on or off that is null\n");
    }

    static std::vector<Ref<ActionSet>> LeaveOutNullSets(std::vector<Ref<ActionSet>> sets) {
        auto firstNull = std::remove(sets.begin(), sets.end(), nullptr);
        if (firstNull != sets.end())
            LOG_ERR("[Actions] A group has a set that is null, so it is left out\n");

        sets.erase(firstNull, sets.end());

        return sets;
    }

    void Actions::Push(const Ref<ActionSet>& set) {
        AddKnownNames(set);
        ChangeSets(set != nullptr, [=] { s_State.Stack.Push(set); });
    }

    void Actions::Pop(const Ref<ActionSet>& set) {
        ChangeSets(set != nullptr, [=] { s_State.Stack.Pop(set); });
    }

    void Actions::Swap(const Ref<ActionSet>& from, const Ref<ActionSet>& to) {
        AddKnownNames(to);
        ChangeSets(from && to, [=] { s_State.Stack.Swap(from, to); });
    }

    void Actions::AddGroup(const void* owner, ActionBlocks blocks, const std::vector<Ref<ActionSet>>& sets) {
        std::for_each(sets.begin(), sets.end(), AddKnownNames);
        s_State.SetChanges.push_back([=, sets = LeaveOutNullSets(sets)] { s_State.Stack.AddGroup(owner, blocks, sets); });
    }

    void Actions::RemoveGroup(const void* owner) {
        s_State.SetChanges.push_back([=] { s_State.Stack.RemoveGroup(owner); });
    }

    void Actions::ReplaceGroup(const void* from, const void* to, ActionBlocks blocks, const std::vector<Ref<ActionSet>>& sets) {
        std::for_each(sets.begin(), sets.end(), AddKnownNames);
        s_State.SetChanges.push_back([=, sets = LeaveOutNullSets(sets)] { s_State.Stack.ReplaceGroup(from, to, blocks, sets); });
    }

    void Actions::Block(const void* owner) {
        s_State.SetChanges.push_back([=] { s_State.Stack.Block(owner); });
    }

    void Actions::Unblock(const void* owner) {
        s_State.SetChanges.push_back([=] { s_State.Stack.Unblock(owner); });
    }

    void Actions::AddKnownNames(const Ref<ActionSet>& set) {
        if (!set)
            return;

        for (const Action& action : set->GetActions()) {
            Action& known = s_State.KnownActions.insert({ action.Name, action }).first->second;
            if (known.Kind != action.Kind && s_State.MixedKinds.insert(action.Name).second)
                LOG_ERR("[Actions] The kind of %s is %s in the set %s, but %s in another one\n", action.Name.c_str(), ActionKindNames.at(action.Kind).c_str(),
                        set->GetCodeName().c_str(), ActionKindNames.at(known.Kind).c_str());

            known = action;
        }
    }

    std::vector<std::string> Actions::GetKnownNames() {
        std::vector<std::string> names;
        for (const auto& [name, action] : s_State.KnownActions)
            names.push_back(name);

        return names;
    }

    bool Actions::IsKnown(const std::string& name) {
        return s_State.KnownActions.count(name) > 0;
    }

    void Actions::Use(const std::vector<GUID>& sets) {
        std::vector<Ref<ActionSet>> allSets;
        for (const AssetEntry& entry : AssetManager::GetAll()) {
            if (entry.Header.Type == ActionSet::TypeName)
                allSets.push_back(AssetManager::Load<ActionSet>(entry.Header.ID));
        }

        for (const Ref<ActionSet>& set : allSets)
            AddKnownNames(set);

        for (const GUID& id : sets) {
            Ref<ActionSet> set = AssetManager::Load<ActionSet>(id);

            bool isFound = set->GetID() == id;
            if (isFound)
                Push(set);
        }
    }

    static void CheckAtEndOfFrame(const std::string& name) {
        if (s_State.KnownActions.count(name) == 0)
            s_State.UncheckedNames.insert(name);
    }

    static void CheckNames() {
        if (s_State.KnownActions.empty())
            return;

        std::vector<std::string> known = Actions::GetKnownNames();
        for (const std::string& name : std::exchange(s_State.UncheckedNames, {})) {
            if (s_State.KnownActions.count(name) == 0 && s_State.WrongNames.insert(name).second)
                LOG_ERR("[Actions] %s isn't an action. Did you mean %s?\n", name.c_str(), FindClosest(name, known).c_str());
        }
    }

    Listener Actions::Listen(const std::vector<std::string>& names, ActionMoment moment, const std::function<void(const ActionEvent&)>& onMoment) {
        for (const std::string& name : names)
            CheckAtEndOfFrame(name);

        return Events::Listen<ActionEvent>([=](const ActionEvent& event) {
            if (event.Moment == moment && std::find(names.begin(), names.end(), event.Name) != names.end())
                onMoment(event);
        });
    }

    static bool HadMoment(const std::string& name, ActionMoment moment) {
        CheckAtEndOfFrame(name);

        const auto& moments = s_State.IsInStep ? s_State.StepMoments : s_State.FrameMoments;
        return moments.count({ name, moment }) > 0;
    }

    bool Actions::WasStarted(const std::string& name) { return HadMoment(name, ActionMoment::Started); }
    bool Actions::WasTriggered(const std::string& name) { return HadMoment(name, ActionMoment::Triggered); }
    bool Actions::WasStopped(const std::string& name) { return HadMoment(name, ActionMoment::Stopped); }
    bool Actions::WasCanceled(const std::string& name) { return HadMoment(name, ActionMoment::Canceled); }

    static const ActionStack::ActiveAction* FindAction(const std::string& name) {
        CheckAtEndOfFrame(name);
        return s_State.Stack.Find(name);
    }

    static const ActionStack::ActiveAction* FindHeldAction(const std::string& name) {
        const ActionStack::ActiveAction* action = FindAction(name);
        return action && action->IsGoingOn ? action : nullptr;
    }

    bool Actions::IsHeld(const std::string& name) {
        return FindHeldAction(name) != nullptr;
    }

    float Actions::GetHeldTime(const std::string& name) {
        const ActionStack::ActiveAction* action = FindHeldAction(name);
        return action ? action->HeldTime : 0.0f;
    }

    float Actions::GetProgress(const std::string& name) {
        const ActionStack::ActiveAction* action = FindHeldAction(name);
        return action ? action->GetProgress() : 0.0f;
    }

    static Vec2f GetValue(const std::string& name, ActionKind kind) {
        const ActionStack::ActiveAction* action = FindAction(name);
        if (!action)
            return { 0.0f, 0.0f };

        ActionKind actual = action->Description.Kind;
        if (actual == kind)
            return action->Value;

        if (s_State.WrongKinds.insert(name).second)
            LOG_ERR("[Actions] The kind of %s is %s, not %s, so its value is zero\n", name.c_str(), ActionKindNames.at(actual).c_str(), ActionKindNames.at(kind).c_str());

        return { 0.0f, 0.0f };
    }

    Vec2f Actions::GetAxis2D(const std::string& name) {
        return GetValue(name, ActionKind::Axis2D);
    }

    float Actions::GetAxis(const std::string& name) {
        return GetValue(name, ActionKind::Axis).X;
    }

    // From the highest set that is on, or else from the last one that was. Inputs that can't work are left out.
    std::vector<ActionInput> Actions::GetInputs(const std::string& name) {
        const ActionStack::ActiveAction* active = FindAction(name);
        auto known = s_State.KnownActions.find(name);
        if (!active && known == s_State.KnownActions.end())
            return {};

        const Action& action = active ? active->Description : known->second;

        std::vector<ActionInput> working;
        std::copy_if(action.Inputs.begin(), action.Inputs.end(), std::back_inserter(working), [&](const ActionInput& input) {
            return input.Fits(action.Kind) && std::all_of(input.Codes.begin(), input.Codes.end(), [](const InputCode& code) { return code.IsKnown(); });
        });

        return working;
    }

    InputDevice Actions::GetDevice() {
        return s_State.InUse.Device;
    }

    GamepadKind Actions::GetGamepadKind() {
        return s_State.InUse.Kind;
    }

    // Goes before all inputs of the frame, so it is right when an action's listener asks
    static void ApplyDeviceInUse() {
        DeviceChanged next = s_State.NextInUse;
        DeviceChanged before = std::exchange(s_State.InUse, next);
        if (before.Device != next.Device || before.Gamepad != next.Gamepad || before.Kind != next.Kind)
            Events::Send(next);
    }

    static void SendMoments() {
        for (const ActionEvent& moment : s_State.Stack.TakeMoments()) {
            if (moment.Moment != ActionMoment::Ongoing) {
                s_State.FrameMoments.insert({ moment.Name, moment.Moment });
                s_State.StepMoments.insert({ moment.Name, moment.Moment });
            }

            Events::Send(moment);
        }
    }

    static void ChangeInput(const InputCode& input, bool isDown) {
        s_State.InputChanges.push_back([=] { s_State.Stack.SetInput(input, { isDown ? 1.0f : 0.0f, 0.0f }); });
    }

    static Vec2f FindStrongest(const std::map<int, Vec2f>& byGamepad) {
        Vec2f strongest = s_Rest;
        for (auto [gamepad, value] : byGamepad) {
            if (value.Magnitude() > strongest.Magnitude())
                strongest = value;
        }

        return strongest;
    }

    // A gamepad sends a whole stick or d-pad. These are its parts: each axis of a stick, and the four sides of the d-pad from 0 to 1.
    static std::map<GamepadCode, Vec2f> SplitIntoSides(GamepadCode input, Vec2f value) {
        auto oneWay = [](float amount) { return Vec2f(std::max(amount, 0.0f), 0.0f); };

        switch (input) {
            case GamepadCode::LeftStick:
                return { { GamepadCode::LeftStickX, { value.X, 0.0f } }, { GamepadCode::LeftStickY, { value.Y, 0.0f } } };

            case GamepadCode::RightStick:
                return { { GamepadCode::RightStickX, { value.X, 0.0f } }, { GamepadCode::RightStickY, { value.Y, 0.0f } } };

            case GamepadCode::DPad:
                return { { GamepadCode::DPadUp, oneWay(value.Y) }, { GamepadCode::DPadDown, oneWay(-value.Y) },
                         { GamepadCode::DPadLeft, oneWay(-value.X) }, { GamepadCode::DPadRight, oneWay(value.X) } };

            default:
                return {};
        }
    }

    static void ChangeGamepadInput(int gamepad, GamepadCode input, Vec2f value) {
        std::map<GamepadCode, Vec2f> changes = SplitIntoSides(input, value);
        changes[input] = value;

        const InputSettings& settings = InputSettings::GetCurrent();
        for (auto& [changed, amount] : changes) {
            bool hasOwnZone = settings.DeadZones.count(changed) > 0;
            DeadZone zone = settings.GetDeadZone(hasOwnZone ? changed : input);

            Vec2f& current = s_State.GamepadInputs[changed][gamepad];
            current = zone.RemoveFrom(amount, current != s_Rest);
            amount = FindStrongest(s_State.GamepadInputs[changed]);
        }

        s_State.InputChanges.push_back([=] {
            for (const auto& [changed, amount] : changes)
                s_State.Stack.SetInput(changed, amount);
        });
    }

    static void LetGoOfEverything() {
        for (const auto& [input, byGamepad] : std::exchange(s_State.GamepadInputs, {})) {
            for (const auto& [gamepad, value] : byGamepad) {
                if (value != s_Rest)
                    s_State.WaitingForRest.insert({ gamepad, input });
            }
        }

        s_State.InputChanges.push_back([] { s_State.Stack.ReleaseInputs(); });
    }

    // Lets go of what the gamepad holds as soon as it isn't heard any more
    static void RefreshIsGamepadHeard() {
        bool isHeard = s_State.HasFocus || (InputSettings::GetCurrent().GamepadWithoutFocus && !s_State.IsMinimized);
        bool wasHeard = std::exchange(s_State.IsGamepadHeard, isHeard);
        if (wasHeard && !isHeard)
            LetGoOfEverything();
    }

    // Only a new push counts. A stick that is held while the player types would change the device every frame
    static void UseGamepadIfPushed(const GamepadInputEvent& event) {
        std::pair<int, GamepadCode> source = { event.GetGamepad(), event.GetInput() };
        bool wasPushed = s_State.Pushed.count(source) > 0;
        bool isPushed = InputSettings::GetCurrent().GetDeadZone(event.GetInput()).RemoveFrom(event.GetValue(), wasPushed) != s_Rest;

        if (!isPushed)
            s_State.Pushed.erase(source);
        else if (s_State.Pushed.insert(source).second && s_State.IsGamepadHeard)
            s_State.NextInUse = { InputDevice::Gamepad, event.GetGamepad(), s_State.GamepadKinds[event.GetGamepad()] };
    }

    static void MoveGamepad(const GamepadInputEvent& event) {
        std::pair<int, GamepadCode> source = { event.GetGamepad(), event.GetInput() };
        std::set<std::pair<int, GamepadCode>>& waiting = s_State.WaitingForRest;

        RefreshIsGamepadHeard();
        UseGamepadIfPushed(event);

        bool isIgnored = event.IsHandled() || !s_State.IsGamepadHeard;
        if (event.GetValue().Magnitude() < InputSettings::GetCurrent().GetDeadZone(event.GetInput()).MovesFrom)
            waiting.erase(source);
        else if (isIgnored)
            waiting.insert(source);

        if (!s_State.IsGamepadHeard)
            return;

        bool isAtRest = isIgnored || waiting.count(source) > 0;
        ChangeGamepadInput(event.GetGamepad(), event.GetInput(), isAtRest ? s_Rest : event.GetValue());
    }

    // Its buttons are shown before it is used, unless the last one used is still there
    static void AddGamepad(int gamepad, GamepadKind kind) {
        DeviceChanged& next = s_State.NextInUse;
        bool isLastStillThere = s_State.GamepadKinds.count(next.Gamepad) > 0;
        if (!isLastStillThere)
            next = { next.Device, gamepad, kind };

        s_State.GamepadKinds[gamepad] = kind;
    }

    static void EraseGamepad(std::set<std::pair<int, GamepadCode>>& inputs, int gamepad) {
        for (auto input = inputs.begin(); input != inputs.end();)
            input = input->first == gamepad ? inputs.erase(input) : std::next(input);
    }

    // What another gamepad holds goes on. The game hears of the loss once the actions are canceled
    static void LoseGamepad(int gamepad) {
        EraseGamepad(s_State.WaitingForRest, gamepad);
        EraseGamepad(s_State.Pushed, gamepad);
        s_State.GamepadKinds.erase(gamepad);

        std::map<GamepadCode, Vec2f> changes;
        for (auto& [input, byGamepad] : s_State.GamepadInputs) {
            if (byGamepad.erase(gamepad) > 0)
                changes[input] = FindStrongest(byGamepad);
        }

        DeviceChanged& next = s_State.NextInUse;
        bool wasInUse = next.Device == InputDevice::Gamepad && next.Gamepad == gamepad;
        if (wasInUse)
            next.Device = InputDevice::KeyboardAndMouse;

        auto other = s_State.GamepadKinds.begin();
        bool hasOther = other != s_State.GamepadKinds.end();
        if (next.Gamepad == gamepad && hasOther)
            next = { next.Device, other->first, other->second };

        s_State.InputChanges.push_back([=] {
            for (const auto& [input, amount] : changes)
                s_State.Stack.SetInput(input, amount, ActionMoment::Canceled);

            if (wasInUse || !hasOther)
                s_State.Stack.CancelUnheldFrom(InputDevice::Gamepad);

            SendMoments();
            Events::Send(DeviceLost { gamepad, wasInUse });
        });
    }

    static void AddWheel(float amount) {
        s_State.Wheel += amount;

        float& notches = s_State.WheelNotches;
        notches = notches * amount < 0.0f ? amount : notches + amount;

        for (; std::abs(notches) >= 1.0f; notches -= std::copysign(1.0f, notches)) {
            MouseCode direction = notches > 0.0f ? MouseCode::WheelUp : MouseCode::WheelDown;
            ChangeInput(direction, true);
            ChangeInput(direction, false);
        }
    }

    void Actions::SetFocus(bool hasFocus) {
        s_State.HasFocus = hasFocus;
        RefreshIsGamepadHeard();
        if (!hasFocus)
            s_State.InputChanges.push_back([] { s_State.Stack.ReleaseKeysAndMouse(); });

        s_State.MousePosition.reset();
    }

    void Actions::SetMinimized(bool isMinimized) {
        s_State.IsMinimized = isMinimized;
        RefreshIsGamepadHeard();
    }

    static void MoveMouse(const MouseMovedEvent& event) {
        if (!s_State.HasFocus)
            return;

        Vec2f to = event.getPos();
        Vec2f from = std::exchange(s_State.MousePosition, to).value_or(to);

        if (!event.IsHandled())
            s_State.MouseMove += Vec2f(to.X - from.X, from.Y - to.Y);
    }

    // Moving the mouse isn't enough, as a shaking desk does that too
    static bool IsNewPress(const Event& event) {
        if (event.GetEventType() == EventType::KeyPressed)
            return static_cast<const KeyPressedEvent&>(event).GetRepeatCount() == 0;

        if (event.GetEventType() == EventType::MouseScrolled) {
            auto& scroll = static_cast<const MouseScrolledEvent&>(event);
            return scroll.GetXOffset() != 0.0f || scroll.GetYOffset() != 0.0f;
        }

        return event.GetEventType() == EventType::MouseButtonPressed;
    }

    void Actions::OnEvent(Event& event) {
        if (IsNewPress(event))
            s_State.NextInUse.Device = InputDevice::KeyboardAndMouse;

        switch (event.GetEventType()) {
            case EventType::KeyReleased:
                ChangeInput((KeyCode)static_cast<KeyReleasedEvent&>(event).GetKeyCode(), false);
                return;
            case EventType::MouseButtonReleased:
                ChangeInput(static_cast<MouseButtonReleasedEvent&>(event).GetButton(), false);
                return;
            case EventType::WindowLostFocus:
            case EventType::WindowFocus:
                if (!Input::IsScripted())
                    SetFocus(event.GetEventType() == EventType::WindowFocus);
                return;
            case EventType::MouseMoved:
                MoveMouse(static_cast<MouseMovedEvent&>(event));
                return;
            case EventType::GamepadInput:
                MoveGamepad(static_cast<GamepadInputEvent&>(event));
                return;
            case EventType::GamepadFound:
                AddGamepad(static_cast<GamepadFoundEvent&>(event).GetGamepad(), static_cast<GamepadFoundEvent&>(event).GetKind());
                return;
            case EventType::GamepadLost:
                LoseGamepad(static_cast<GamepadLostEvent&>(event).GetGamepad());
                return;
            default:
                break;
        }

        if (event.IsHandled())
            return;

        switch (event.GetEventType()) {
            case EventType::KeyPressed:
                if (auto& press = static_cast<KeyPressedEvent&>(event); press.GetRepeatCount() == 0)
                    ChangeInput((KeyCode)press.GetKeyCode(), true);
                break;
            case EventType::MouseButtonPressed:
                ChangeInput(static_cast<MouseButtonPressedEvent&>(event).GetButton(), true);
                break;
            case EventType::MouseScrolled:
                AddWheel(static_cast<MouseScrolledEvent&>(event).GetYOffset());
                break;
            default:
                break;
        }
    }

    static void ApplySetChanges() {
        for (int round = 0; !s_State.SetChanges.empty(); round++) {
            if (round == s_MaxSetChangeRounds) {
                LOG_ERR("[Actions] Listeners keep turning sets on and off in a circle\n");
                s_State.SetChanges.clear();
                return;
            }

            for (const auto& change : std::exchange(s_State.SetChanges, {}))
                change();

            SendMoments();
        }
    }

    void Actions::Update(float ts) {
        RefreshIsGamepadHeard();

        s_State.FrameMoments.clear();
        ApplyDeviceInUse();

        s_State.Stack.AddTime(ts);

        float wheel = std::exchange(s_State.Wheel, 0.0f);
        s_State.Stack.ReplaceLastAmount(MouseCode::Wheel, { wheel, 0.0f });

        Vec2f move = std::exchange(s_State.MouseMove, s_Rest);
        s_State.Stack.ReplaceLastAmount(MouseCode::Move, move);

        SendMoments();
        ApplySetChanges();

        while (s_State.Stack.CountNextByTime()) {
            SendMoments();
            ApplySetChanges();
        }

        s_State.Stack.SetInput(MouseCode::Wheel, { wheel, 0.0f });
        SendMoments();
        ApplySetChanges();

        s_State.Stack.SetInput(MouseCode::Move, move);
        SendMoments();
        ApplySetChanges();

        for (const auto& change : std::exchange(s_State.InputChanges, {})) {
            change();
            SendMoments();
            ApplySetChanges();
        }

        s_State.Stack.AddOngoing();
        SendMoments();

        if (!s_State.UncheckedNames.empty())
            CheckNames();
    }

    void Actions::BeginStep() {
        s_State.IsInStep = true;
    }

    void Actions::EndStep() {
        s_State.IsInStep = false;
        s_State.StepMoments.clear();
    }

    void Actions::Reset() {
        s_State = {};
    }
}
