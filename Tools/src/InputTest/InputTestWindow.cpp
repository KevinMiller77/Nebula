#include "../Commands.h"

#include <algorithm>
#include <cstdio>

#include <Audio/AudioCore.h>
#include <Core/Application.h>
#include <Core/EngineAssets.h>

#include "FormatText.h"
#include "InputTest.h"
#include "SurfaceDrawing.h"

namespace Thane {
    static constexpr char s_FontPath[] = "fonts/Roboto-Medium.ttf";

    LogStr( SaidByPlayer, "Said by the player" );

    static constexpr float s_SideWidth  = 300.0f;
    static constexpr float s_BarHeight  = 64.0f;
    static constexpr float s_TextSize   = 18.0f;
    static constexpr float s_TitleSize  = 34.0f;
    static constexpr float s_TitleSpace = 190.0f;

    static constexpr ImGuiWindowFlags s_PanelFlags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoDocking | ImGuiWindowFlags_NoSavedSettings;

    class InputTestLayer : public Layer {
    public:
        explicit InputTestLayer(const Ref<InputTest>& test) : Layer("InputTest"), m_Test(test) {}

        void OnAttach() override {
            ImGuiIO& io = ImGui::GetIO();
            io.ConfigFlags &= ~(ImGuiConfigFlags_NavEnableGamepad | ImGuiConfigFlags_NavEnableKeyboard);
            io.IniFilename = nullptr;

            std::string font = EngineAssets::Path(s_FontPath);
            m_TextFont = io.Fonts->AddFontFromFileTTF(font.c_str(), s_TextSize / io.FontGlobalScale);
            m_TitleFont = io.Fonts->AddFontFromFileTTF(font.c_str(), s_TitleSize / io.FontGlobalScale);
        }

        void OnPlatformEvent(Event& event) override { m_Test->OnEvent(event); }
        void OnUpdate(float ts) override { m_Test->Update(ts); }

        void OnImGuiRender() override {
            ImGui::PushFont(m_TextFont);

            ImVec2 size = ImGui::GetMainViewport()->Size;
            float middle = size.x - s_SideWidth * 2.0f;
            DrawPanel("Devices", { 0.0f, 0.0f }, { s_SideWidth, size.y }, 0, [&] { DrawDevices(); });
            DrawPanel("Test", { s_SideWidth, 0.0f }, { middle, size.y - s_BarHeight }, ImGuiWindowFlags_NoInputs, [&] { DrawTest(); });
            DrawPanel("Answers", { s_SideWidth, size.y - s_BarHeight }, { middle, s_BarHeight }, 0, [&] { DrawAnswers(); });
            DrawPanel("Heard", { size.x - s_SideWidth, 0.0f }, { s_SideWidth, size.y }, ImGuiWindowFlags_NoInputs, [&] { DrawHeard(); });

            ImGui::PopFont();
        }

    private:
        template<typename T>
        void DrawPanel(const char* name, ImVec2 position, ImVec2 size, ImGuiWindowFlags flags, const T& draw) {
            ImVec2 corner = ImGui::GetMainViewport()->Pos;
            ImGui::SetNextWindowPos({ corner.x + position.x, corner.y + position.y });
            ImGui::SetNextWindowSize(size);
            ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(16.0f, 14.0f));
            ImGui::Begin(name, nullptr, s_PanelFlags | flags);
            draw();
            ImGui::End();
            ImGui::PopStyleVar();
        }

        bool FindUse(const ControlSurface& surface, SurfaceUse& use) const {
            use = { &surface };
            if (!surface.IsGamepad())
                return true;

            const auto& gamepads = m_Test->GetWatcher().GetGamepads();
            auto found = std::find_if(gamepads.begin(), gamepads.end(), [&](const auto& gamepad) { return gamepad.second == surface.Kind; });
            if (found == gamepads.end())
                return false;

            use.Gamepad = found->first;
            return true;
        }

        void DrawDevices() {
            const InputReport& report = m_Test->GetReport();
            for (const ControlSurface& surface : ControlSurface::GetAll()) {
                bool isTested = m_Test->GetStep() && m_Test->GetTested().Surface == &surface;
                SurfaceUse use;
                bool isConnected = FindUse(surface, use);

                ImGui::PushID(surface.Name.c_str());
                ImGui::TextUnformatted(surface.Name.c_str());
                ImGui::TextColored(ImGui::ColorConvertU32ToFloat4(isTested ? TestColors::Wanted : TestColors::Quiet), "%s",
                                   isTested ? "testing now" : report.IsTested(surface.Name) ? "tested" : isConnected ? "ready" : "not connected");

                if (size_t worked = report.Count(StepOutcome::Worked, surface.Name); worked > 0)
                    ImGui::TextWrapped("%zu worked, %zu odd, %zu failed", worked, report.Count(StepOutcome::Odd, surface.Name), report.Count(StepOutcome::Failed, surface.Name));
                if (!isTested && isConnected && ImGui::Button("Test it"))
                    m_Test->Start(use);

                ImGui::Dummy({ 0.0f, 10.0f });
                ImGui::PopID();
            }

            if (ImGui::Button("Finish"))
                Application::Get()->RequestExit();
        }

        void DrawTitle(const std::string& above, const std::string& title, const std::string& below) {
            ImGui::TextDisabled("%s", above.c_str());
            ImGui::PushFont(m_TitleFont);
            ImGui::TextWrapped("%s", title.c_str());
            ImGui::PopFont();
            ImGui::TextWrapped("%s", below.c_str());
        }

        void DrawTest() {
            const InputStep* step = m_Test->GetStep();
            if (!step) {
                DrawTitle("Thane input test", "Use the device you want to test next", "Press a key, click here, or press a button on a gamepad.");
                DrawProblems();
                return;
            }

            const ControlSurface& surface = *m_Test->GetTested().Surface;
            DrawTitle(FormatText("%s, %s, step %zu of %zu", surface.Name.c_str(), step->Group.c_str(), m_Test->GetStepNumber(), m_Test->GetStepCount()), step->Title, step->Help);
            ImGui::PushStyleColor(ImGuiCol_Text, TestColors::Pressed);
            ImGui::TextWrapped("%s", m_Test->GetStatus().c_str());
            ImGui::PopStyleColor();

            ImVec2 corner = ImGui::GetWindowPos();
            ImVec2 size = ImGui::GetWindowSize();
            DrawSurface(*m_Test, surface, { corner.x + 16.0f, corner.y + s_TitleSpace }, { size.x - 32.0f, size.y - s_TitleSpace - 20.0f });
        }

        void DrawProblems() {
            ImGui::Dummy({ 0.0f, 14.0f });
            for (const StepResult& result : m_Test->GetReport().GetResults()) {
                if (result.Outcome != StepOutcome::Odd && result.Outcome != StepOutcome::Failed)
                    continue;

                ImGui::PushStyleColor(ImGuiCol_Text, GetOutcomeColor(result.Outcome));
                ImGui::TextWrapped("%s: %s", result.Surface.c_str(), result.Title.c_str());
                ImGui::PopStyleColor();
                for (const std::string& note : result.Notes)
                    ImGui::TextWrapped("    %s", note.c_str());
            }

            ImGui::Dummy({ 0.0f, 14.0f });
            ImGui::TextDisabled("Log: %s", m_Test->GetReport().GetFile().u8string().c_str());
        }

        void DrawAnswers() {
            const InputStep* step = m_Test->GetStep();
            if (!step)
                return;

            std::string group = step->Group;
            if (ImGui::Button("It doesn't work"))
                m_Test->Answer(StepOutcome::Failed, LogStr::SaidByPlayer);
            ImGui::SameLine();
            if (ImGui::Button("It was odd"))
                m_Test->Answer(StepOutcome::Odd, LogStr::SaidByPlayer);
            ImGui::SameLine();
            if (ImGui::Button("Not on this one"))
                m_Test->Answer(StepOutcome::Missing, "");
            ImGui::SameLine();
            if (ImGui::Button(("Skip: " + group).c_str()))
                m_Test->SkipGroup();
            ImGui::SameLine();
            if (ImGui::Button("Stop this device"))
                m_Test->Stop();
        }

        void DrawHeard() {
            ImGui::TextUnformatted("What Thane hears");
            ImGui::TextDisabled("Blue: the device. White: its actions");
            ImGui::Separator();

            const std::vector<HeardLine>& lines = m_Test->GetWatcher().GetLines();
            size_t fitting = (size_t)std::max(ImGui::GetContentRegionAvail().y / ImGui::GetTextLineHeightWithSpacing(), 1.0f);
            for (size_t i = lines.size() > fitting ? lines.size() - fitting : 0; i < lines.size(); i++) {
                ImGui::PushStyleColor(ImGuiCol_Text, lines[i].IsAction ? TestColors::Label : TestColors::Pressed);
                ImGui::TextUnformatted(lines[i].Text.c_str());
                ImGui::PopStyleColor();
            }
        }

        Ref<InputTest> m_Test;

        ImFont* m_TextFont = nullptr;
        ImFont* m_TitleFont = nullptr;
    };

    class InputTestApp : public Application {
    public:
        explicit InputTestApp(const Ref<InputTest>& test) : Application(WindowInfo("Thane input test", 1500, 860)) {
            Audio::Shutdown();
            PushLayer(CreateRef<InputTestLayer>(test));
        }
    };

    bool Commands::TestInput(const std::filesystem::path& logFolder) {
        Ref<InputTest> test = CreateRef<InputTest>(logFolder);
        {
            InputTestApp app(test);
            app.Run();
            test->Finish();
        }

        const InputReport& report = test->GetReport();
        printf("%zu worked, %zu odd, %zu failed\n%s\n", report.Count(StepOutcome::Worked), report.Count(StepOutcome::Odd), report.Count(StepOutcome::Failed), report.GetFile().u8string().c_str());

        return report.Count(StepOutcome::Failed) == 0;
    }
}
