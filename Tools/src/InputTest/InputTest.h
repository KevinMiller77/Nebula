#pragma once

#include <filesystem>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "InputReport.h"
#include "InputSteps.h"
#include "InputWatcher.h"

namespace Thane {
    class InputTest {
    public:
        explicit InputTest(const std::filesystem::path& logFolder) : m_Report(logFolder) {}

        void OnEvent(Event& event);
        void Update(float ts);

        void Start(const SurfaceUse& use);
        void Stop();
        void Finish();

        void Answer(StepOutcome outcome, const std::string& note);
        void SkipGroup();

        const InputStep* GetStep() const { return IsRunning() ? &m_Steps[m_Current] : nullptr; }
        size_t GetStepNumber() const { return m_Current + 1; }
        size_t GetStepCount() const { return m_Steps.size(); }
        const std::string& GetStatus() const { return m_Status; }

        const SurfaceUse& GetTested() const { return m_Tested; }
        const InputWatcher& GetWatcher() const { return m_Watcher; }
        const InputReport& GetReport() const { return m_Report; }

    private:
        bool IsRunning() const { return m_Current < m_Steps.size(); }

        void BeginStep(size_t step);
        void FinishStep(StepOutcome outcome, std::vector<std::string> notes);
        void EndSurface(bool isWhole);

        bool WaitForGamepad();
        void ForgetGamepad(int gamepad);
        std::vector<std::string> FindOthers() const;

        InputWatcher m_Watcher;
        InputReport m_Report;

        SurfaceUse m_Tested;
        std::set<std::pair<std::string, int>> m_Done;
        Ref<ActionSet> m_ControlActions;

        std::vector<InputStep> m_Steps;
        size_t m_Current = 0;

        float m_Time = 0.0f;
        std::string m_Status;
        std::vector<std::string> m_Notes;
    };
}
