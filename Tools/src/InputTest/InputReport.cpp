#include "InputReport.h"

#include <algorithm>
#include <ctime>

#include <Core/PlatformInfo.h>
#include <Utils/EnumNames.h>
#include <Utils/Logging.h>
#include "FormatText.h"

namespace Thane {
    static constexpr size_t s_HeardLines = 12;

#if defined(THN_PLATFORM_MACOS)
    static constexpr char s_System[] = "macOS";
#elif defined(THN_PLATFORM_WINDOWS)
    static constexpr char s_System[] = "Windows";
#else
    static constexpr char s_System[] = "Linux";
#endif

    static const EnumNames<StepOutcome> s_OutcomeNames = {
        THN_NAME(StepOutcome, Worked), THN_NAME(StepOutcome, Odd), THN_NAME(StepOutcome, Failed), THN_NAME(StepOutcome, Missing)
    };

    InputReport::InputReport(const std::filesystem::path& folder) {
        std::time_t now = std::time(nullptr);
        char name[64];
        std::strftime(name, sizeof(name), "%Y-%m-%d_%H-%M-%S.txt", std::localtime(&now));

        std::error_code error;
        std::filesystem::create_directories(folder, error);
        m_File = std::filesystem::absolute(folder / name, error);

        m_Text.open(m_File);
        if (!m_Text)
            LOG_ERR("[InputTest] Can't write %s. The results are only on the screen\n", m_File.u8string().c_str());

        m_Text << "Thane input test on " << s_System << std::endl;
    }

    void InputReport::BeginSurface(const SurfaceUse& use) {
        m_Text << "\n== " << use.Surface->Name << (use.Surface->IsGamepad() ? FormatText(", number %d", use.Gamepad) : "") << std::endl;
    }

    // What was heard before a problem is written too, because the player can't show it again later
    void InputReport::Add(const StepResult& result, const std::vector<HeardLine>& heard) {
        m_Results.push_back(result);
        m_Text << FormatText("%-8s %s", s_OutcomeNames.at(result.Outcome).c_str(), result.Title.c_str()) << "\n";
        for (const std::string& note : result.Notes)
            m_Text << "         - " << note << "\n";

        bool isProblem = result.Outcome == StepOutcome::Odd || result.Outcome == StepOutcome::Failed;
        size_t first = heard.size() > s_HeardLines ? heard.size() - s_HeardLines : 0;
        for (size_t i = first; isProblem && i < heard.size(); i++)
            m_Text << "           " << (heard[i].IsAction ? "action " : "device ") << heard[i].Text << "\n";

        m_Text.flush();
    }

    void InputReport::EndSurface(const SurfaceUse& use, bool isWhole) {
        const ControlSurface& surface = *use.Surface;
        m_WholeSurfaces[surface.Name] |= isWhole;

        m_Text << "-- " << surface.Name << (isWhole ? ": " : ", stopped early: ") << Count(StepOutcome::Worked, surface.Name) << " worked, " << Count(StepOutcome::Odd, surface.Name) << " odd, "
               << Count(StepOutcome::Failed, surface.Name) << " failed, " << Count(StepOutcome::Missing, surface.Name) << " not on this one\n";

        m_Text << "   Thane doesn't read:";
        for (const std::string& name : surface.NotRead)
            m_Text << (&name == &surface.NotRead.front() ? " " : "; ") << name;
        m_Text << std::endl;
    }

    void InputReport::Finish() {
        m_Text << "\nAll together: " << Count(StepOutcome::Worked) << " worked, " << Count(StepOutcome::Odd) << " odd, " << Count(StepOutcome::Failed) << " failed\n";
        for (const ControlSurface& surface : ControlSurface::GetAll()) {
            if (!IsTested(surface.Name))
                m_Text << "Not tested to the end: " << surface.Name << "\n";
        }

        m_Text.flush();
    }

    size_t InputReport::Count(StepOutcome outcome, const std::string& surface) const {
        return std::count_if(m_Results.begin(), m_Results.end(), [&](const StepResult& result) { return result.Outcome == outcome && (surface.empty() || result.Surface == surface); });
    }

    bool InputReport::IsTested(const std::string& surface) const {
        auto whole = m_WholeSurfaces.find(surface);
        return whole != m_WholeSurfaces.end() && whole->second;
    }
}
