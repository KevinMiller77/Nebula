#include "Actions.h"

#include <functional>
#include <utility>
#include <vector>

#include <Core/Input.h>
#include <Events/Events.h>
#include <Events/KeyEvent.h>
#include <Events/MouseEvent.h>
#include <Utils/Logging.h>
#include "ActionStack.h"

namespace Thane {
    struct ActionState {
        ActionStack Stack;

        std::vector<std::function<void()>> SetChanges;
        std::vector<std::function<void()>> InputChanges;
    };

    static ActionState s_State;

    static void ChangeSets(bool hasSets, const std::function<void()>& change) {
        if (hasSets)
            s_State.SetChanges.push_back(change);
        else
            LOG_ERR("[Actions] Can't turn a set on or off that is null\n");
    }

    void Actions::Push(const Ref<ActionSet>& set) {
        ChangeSets(set != nullptr, [=] { s_State.Stack.Push(set); });
    }

    void Actions::Pop(const Ref<ActionSet>& set) {
        ChangeSets(set != nullptr, [=] { s_State.Stack.Pop(set); });
    }

    void Actions::Swap(const Ref<ActionSet>& from, const Ref<ActionSet>& to) {
        ChangeSets(from && to, [=] { s_State.Stack.Swap(from, to); });
    }

    static void ChangeInput(const InputCode& input, bool isDown) {
        s_State.InputChanges.push_back([=] { s_State.Stack.SetInput(input, { isDown ? 1.0f : 0.0f, 0.0f }); });
    }

    void Actions::OnEvent(Event& event) {
        switch (event.GetEventType()) {
            case EventType::KeyReleased:
                ChangeInput((KeyCode)static_cast<KeyReleasedEvent&>(event).GetKeyCode(), false);
                return;
            case EventType::MouseButtonReleased:
                ChangeInput(static_cast<MouseButtonReleasedEvent&>(event).getButton(), false);
                return;
            case EventType::WindowLostFocus:
                if (!Input::IsScripted())
                    s_State.InputChanges.push_back([] { s_State.Stack.ReleaseInputs(); });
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
                ChangeInput(static_cast<MouseButtonPressedEvent&>(event).getButton(), true);
                break;
            default:
                break;
        }
    }

    static void SendMoments() {
        for (const ActionEvent& moment : s_State.Stack.TakeMoments())
            Events::Send(moment);
    }

    static void ApplySetChanges() {
        for (const auto& change : std::exchange(s_State.SetChanges, {}))
            change();

        SendMoments();
    }

    void Actions::Update(float ts) {
        s_State.Stack.AddTime(ts);
        ApplySetChanges();

        for (const auto& change : std::exchange(s_State.InputChanges, {})) {
            change();
            SendMoments();
            ApplySetChanges();
        }

        s_State.Stack.AddOngoing();
        SendMoments();
    }

    void Actions::Reset() {
        s_State = {};
    }
}
