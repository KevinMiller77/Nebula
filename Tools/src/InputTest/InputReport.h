#pragma once

#include <filesystem>
#include <fstream>
#include <map>
#include <string>
#include <vector>

#include "InputSteps.h"

namespace Thane {
    struct StepResult {
        std::string Surface;
        std::string Title;
        std::vector<InputCode> Wanted;

        StepOutcome Outcome = StepOutcome::Waiting;
        std::vector<std::string> Notes;
    };

    class InputReport {
    public:
        explicit InputReport(const std::filesystem::path& folder);

        void BeginSurface(const SurfaceUse& use);
        void Add(const StepResult& result, const std::vector<HeardLine>& heard);
        void EndSurface(const SurfaceUse& use, bool isWhole);
        void Finish();

        const std::filesystem::path& GetFile() const { return m_File; }
        const std::vector<StepResult>& GetResults() const { return m_Results; }

        size_t Count(StepOutcome outcome, const std::string& surface = "") const;
        bool IsTested(const std::string& surface) const;

    private:
        std::filesystem::path m_File;
        std::ofstream m_Text;

        std::vector<StepResult> m_Results;
        std::map<std::string, bool> m_WholeSurfaces;
    };
}
