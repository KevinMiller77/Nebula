#pragma once

#include <functional>
#include <map>
#include <string>
#include <vector>

#include <demo_world.h>
#include <fourwilds_common.h>

namespace Demo {
    constexpr char SwitchedOnBy[] = "FOURWILDS_DEMO";

    struct Words {
        std::string Title;
        std::string Text;
        std::string Code;
    };

    struct Step {
        Words Shown;

        std::function<void()> Begin;
        std::function<bool(float)> IsDone;
        float Seconds = 0.0f;
    };

    struct Proof {
        std::string Text;
        bool IsTrue = false;
    };

    class Director : public Thane::Layer, public Thane::EventListener<Thane::SceneEntered> {
    public:
        Director() : Layer("Demo") {}

        using Layer::OnEvent;

        void OnAttach() override;
        void OnUpdate(float ts) override;
        void OnEvent(Thane::Event& event) override;
        void OnEvent(const Thane::SceneEntered& entered) override;

    private:
        struct Label {
            Thane::Entity Back;
            Thane::Entity Text;
        };

        void WriteSteps();
        void WriteFirstVisit();
        void WriteReturn();
        void WriteTwoKeys();
        void WriteFriendAndBarrel();

        void Say(const Words& words, float seconds);
        void Do(const Words& words, float seconds, const std::function<void()>& begin);
        void Walk(const Words& words, const Thane::Vec2f& target, float seconds = 0.0f);
        void Travel(const Words& words, const std::string& scene);
        void Prove(const Words& words, const std::string& proof, const std::function<bool()>& isTrue);

        void MoveOn(float ts);
        bool MoveTowards(Thane::Entity walker, const Thane::Vec2f& target, float distance, float ts);

        void AddPanel(Thane::Scene& scene);
        void ShowPanel();
        void ShowProofs(const Thane::Vec2f& windowSize);
        void ShowLabels(Thane::Scene& scene);
        void ShowArrow(Thane::Scene& scene);

        std::vector<Step> m_Steps;
        size_t m_Current = 0;
        float m_StepTime = 0.0f;
        bool m_HasBegun = false;

        bool m_IsPaused = false;
        bool m_IsSkipping = false;

        Thane::Vec2f m_WalkTarget;
        std::string m_PointsAt;

        std::map<std::string, std::string> m_FirstIDs;
        std::string m_CarriedKeyID;
        std::vector<Proof> m_Proofs;

        std::map<entt::entity, Label> m_Labels;
        Thane::Entity m_Arrow;

        Thane::Entity m_Panel;
        Thane::Entity m_Title;
        Thane::Entity m_Text;
        Thane::Entity m_Code;
        Thane::Entity m_Help;

        Thane::Entity m_ProofsBack;
        Thane::Entity m_ProofsText;
    };

    Thane::ProjectSettings GetProject();
}
