#include "InputTest.h"

#include <algorithm>

#include <Actions/Actions.h>
#include <Events/GamepadEvent.h>

namespace Thane {
    void InputTest::OnEvent(Event& event) {
        m_Watcher.OnEvent(event);

        if (event.GetEventType() == EventType::GamepadLost && !IsRunning())
            ForgetGamepad(static_cast<GamepadLostEvent&>(event).GetGamepad());
    }

    // One that comes back may be on a cable now, so it is tested again
    void InputTest::ForgetGamepad(int gamepad) {
        for (const ControlSurface& surface : ControlSurface::GetAll()) {
            if (surface.IsGamepad())
                m_Done.erase({ surface.Name, gamepad });
        }
    }

    void InputTest::Update(float ts) {
        m_Watcher.AddTime(ts);

        if (!IsRunning()) {
            std::optional<SurfaceUse> use = m_Watcher.TakeUse();
            if (use && m_Done.count({ use->Surface->Name, use->Gamepad }) == 0)
                Start(*use);
            return;
        }

        m_Time += ts;
        if (WaitForGamepad())
            return;

        StepState state { m_Watcher, m_Tested, m_Time, ts };
        StepOutcome outcome = m_Steps[m_Current].Check(state);
        m_Status = state.Status;

        if (state.Tested.Gamepad != m_Tested.Gamepad) {
            m_Tested = state.Tested;
            m_Watcher.Watch(m_Tested);
        }

        if (outcome != StepOutcome::Waiting)
            FinishStep(outcome, state.Notes);
    }

    void InputTest::Start(const SurfaceUse& use) {
        if (IsRunning())
            Stop();

        m_Tested = use;
        m_ControlActions = InputSteps::MakeControlActions(*use.Surface);
        Actions::Push(m_ControlActions);

        m_Steps = InputSteps::MakeAll(*use.Surface);
        m_Watcher.Watch(use);
        m_Report.BeginSurface(use);
        BeginStep(0);
    }

    void InputTest::Stop() {
        if (!IsRunning())
            return;

        if (m_Steps[m_Current].Set)
            Actions::Pop(m_Steps[m_Current].Set);

        EndSurface(false);
    }

    void InputTest::Finish() {
        Stop();
        m_Report.Finish();
    }

    void InputTest::Answer(StepOutcome outcome, const std::string& note) {
        if (IsRunning())
            FinishStep(outcome, note.empty() ? std::vector<std::string>() : std::vector<std::string> { note });
    }

    void InputTest::SkipGroup() {
        if (!IsRunning())
            return;

        std::string group = m_Steps[m_Current].Group;
        while (IsRunning() && m_Steps[m_Current].Group == group)
            FinishStep(StepOutcome::Missing, {});
    }

    void InputTest::BeginStep(size_t step) {
        m_Current = step;
        m_Time = 0.0f;
        m_Status.clear();
        m_Notes.clear();
        m_Watcher.Forget();

        if (!IsRunning())
            EndSurface(true);
        else if (m_Steps[step].Set)
            Actions::Push(m_Steps[step].Set);
    }

    void InputTest::FinishStep(StepOutcome outcome, std::vector<std::string> notes) {
        const InputStep& step = m_Steps[m_Current];
        if (step.Set)
            Actions::Pop(step.Set);

        if (outcome != StepOutcome::Missing) {
            std::vector<std::string> others = FindOthers();
            notes.insert(notes.end(), others.begin(), others.end());
            notes.insert(notes.end(), m_Notes.begin(), m_Notes.end());
        }

        bool isOdd = outcome == StepOutcome::Worked && !notes.empty();
        m_Report.Add({ m_Tested.Surface->Name, step.Title, step.Wanted, isOdd ? StepOutcome::Odd : outcome, notes }, m_Watcher.GetLines());
        BeginStep(m_Current + 1);
    }

    void InputTest::EndSurface(bool isWhole) {
        m_Report.EndSurface(m_Tested, isWhole);
        m_Done.insert({ m_Tested.Surface->Name, m_Tested.Gamepad });

        Actions::Pop(m_ControlActions);
        m_Steps.clear();
        m_Current = 0;
        m_Watcher.TakeUse();
    }

    // A gamepad that goes away in the middle of another step is a problem of its own. The step waits for it.
    bool InputTest::WaitForGamepad() {
        const auto& gamepads = m_Watcher.GetGamepads();
        if (!m_Tested.Surface->IsGamepad() || m_Steps[m_Current].LosesGamepad || gamepads.count(m_Tested.Gamepad) > 0)
            return false;

        m_Status = "The gamepad is gone. Connect it again";
        if (m_Notes.empty())
            m_Notes.push_back("The gamepad was lost during this step");

        auto back = std::find_if(gamepads.begin(), gamepads.end(), [&](const auto& gamepad) { return gamepad.second == m_Tested.Surface->Kind; });
        if (back != gamepads.end()) {
            m_Tested.Gamepad = back->first;
            m_Watcher.Watch(m_Tested);
        }

        return true;
    }

    // Presses nobody asked for. A key that comes as another one shows up here
    std::vector<std::string> InputTest::FindOthers() const {
        const InputStep& step = m_Steps[m_Current];
        std::vector<InputCode> expected = step.Wanted;
        if (m_Current + 1 < m_Steps.size())
            expected.insert(expected.end(), m_Steps[m_Current + 1].Wanted.begin(), m_Steps[m_Current + 1].Wanted.end());

        std::vector<std::string> notes;
        for (const auto& [input, heard] : m_Watcher.GetInputs()) {
            bool isExpected = step.AllowsOthers || heard.Presses == 0 || std::find(expected.begin(), expected.end(), input) != expected.end();
            if (!isExpected)
                notes.push_back(input.GetName() + " was heard too");
        }

        for (int gamepad : m_Watcher.GetOtherGamepads())
            notes.push_back("Gamepad " + std::to_string(gamepad) + " sent something too. One gamepad may be there twice");

        return notes;
    }
}
