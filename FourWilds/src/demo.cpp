#include <demo.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>

using namespace Thane;

namespace Demo {
    Str( Speed );
    Str( Hits  );
    Str( fast  );

    static constexpr float WalkSpeed = 4.5f;
    static constexpr float FriendDistance = 1.5f;
    static constexpr float FadeSeconds = 0.5f;
    static constexpr float TravelSeconds = 2.0f;
    static constexpr float ProofSeconds = 7.0f;

    static constexpr float PanelHeight = 170.0f;
    static constexpr float ProofsWidth = 360.0f;
    static constexpr float ProofHeight = 23.0f;
    static constexpr size_t ShownProofs = 8;
    static constexpr size_t MostLabels = 60;

    static constexpr int LabelLayer = 50;
    static constexpr int PanelLayer = 100;

    static const Vec4f White = { 1.0f, 1.0f, 1.0f, 1.0f };
    static const Vec4f Gray = { 0.7f, 0.7f, 0.7f, 1.0f };
    static const Vec4f Yellow = { 1.0f, 0.85f, 0.35f, 1.0f };
    static const Vec4f Green = { 0.55f, 0.95f, 0.55f, 1.0f };
    static const Vec4f Dark = { 0.03f, 0.04f, 0.07f, 0.88f };

    void Director::OnAttach() {
        RegisterType<Hits>(Str::Hits);

        UseFade();

        m_IsFast = std::getenv(SwitchedOnBy) == std::string(Str::fast);
        m_Earlier = GetProgress();
        if (m_Earlier.Step == 0)
            RemoveOldSaves();

        WriteSteps();
        m_Current = m_Earlier.Step;
    }

    void Director::UseFade() {
        Ref<FadeTransition> fade = CreateRef<FadeTransition>();
        fade->OutSeconds = fade->InSeconds = FadeSeconds;
        Scenes::SetTransition(fade);
    }

    void Director::WaitForFade(const Words& words) {
        m_Steps.push_back({ words, [this] { m_FadeWait = FadeSeconds; }, [this](float ts) { return (m_FadeWait -= ts) < 0.0f; } });
    }

    void Director::Say(const Words& words, float seconds) {
        m_Steps.push_back({ words, nullptr, nullptr, seconds });
    }

    void Director::Do(const Words& words, float seconds, const std::function<void()>& begin) {
        m_Steps.push_back({ words, begin, nullptr, seconds });
    }

    void Director::Walk(const Words& words, const Vec2f& target, float seconds) {
        m_Steps.push_back({ words, [this, target] { m_WalkTarget = target; }, [this](float ts) { return MoveTowards(FindPersistent(Str::Hero), m_WalkTarget, 0.0f, ts); }, seconds });
    }

    void Director::Travel(const Words& words, const std::string& scene) {
        Walk(words, scene == Str::Cave ? FieldDoor : CaveDoor);

        Words withCode = words;
        withCode.Code = "Scenes::Switch( \"" + scene + "\" );";
        m_Steps.push_back({ withCode, [scene] { Scenes::Switch(scene); }, [scene](float ts) { return Scenes::GetCurrentName() == scene && !Scenes::IsSwitching(); }, TravelSeconds });
    }

    void Director::Prove(const Words& words, const std::string& proof, const std::function<bool()>& isTrue) {
        Check(words, ProofSeconds, proof, isTrue);
    }

    void Director::Check(const Words& words, float seconds, const std::string& proof, const std::function<bool()>& isTrue) {
        Do(words, seconds, [this, proof, isTrue] {
            m_Proofs.push_back({ proof, isTrue() });
            LOG_INF("[Demo] %s: %s\n", m_Proofs.back().IsTrue ? "YES" : "NO", proof.c_str());
            std::fflush(stdout);
        });
    }

    void Director::OnUpdate(float ts) {
        Scene* scene = Scenes::GetCurrent();
        if (!scene)
            return;

        if (!m_IsPaused)
            MoveOn(ts);

        ShowPanel();
        ShowLabels(*scene);
        ShowArrow(*scene);
    }

    void Director::MoveOn(float ts) {
        const Step& step = m_Steps[m_Current];
        if (!m_HasBegun) {
            LOG_INF("[Demo] Step %zu of %zu: %s\n", m_Current + 1, m_Steps.size(), step.Shown.Text.c_str());
            std::fflush(stdout);
        }
        if (!m_HasBegun && step.Begin)
            step.Begin();

        m_HasBegun = true;
        m_StepTime += ts;

        const bool isDone = !step.IsDone || step.IsDone(ts);
        const bool isRead = m_StepTime >= step.Seconds || m_IsFast || (m_IsSkipping && !step.IsDone);
        const bool isLast = m_Current + 1 == m_Steps.size();
        if (isDone && isRead && !isLast) {
            m_Current++;
            m_StepTime = 0.0f;
            m_HasBegun = m_IsSkipping = false;
        }

        Entity hero = FindPersistent(Str::Hero), companion = FindPersistent(Str::Friend);
        if (hero && companion && !m_IsFriendStill)
            MoveTowards(companion, GetPlace(hero), FriendDistance, ts);
    }

    bool Director::MoveTowards(Entity walker, const Vec2f& target, float distance, float ts) {
        const Vec2f way = target - GetPlace(walker);
        const float length = Vec2f::Magnitude(way), left = length - distance;
        const bool isThere = left <= 0.01f;

        AnimInstance& animator = *walker.GetComponent<SpriteAnimatorComponent>().Animator;
        animator.SetFloat(Str::Speed, isThere ? 0.0f : 1.0f);
        if (isThere)
            return true;

        const Vec2f direction = { way.X / length, way.Y / length };
        const float step = std::min(left, WalkSpeed * ts);
        animator.SetFacing(direction);
        Place(walker, GetPlace(walker) + Vec2f(direction.X * step, direction.Y * step));

        return false;
    }

    void Director::OnPlatformEvent(Event& event) {
        EventDispatcher(event).Dispatch<KeyPressedEvent>([this](KeyPressedEvent& key) {
            if (key.GetRepeatCount() > 0)
                return false;

            if (key.GetKeyCode() == (int)KeyCode::Space)
                m_IsPaused = !m_IsPaused;
            if (key.GetKeyCode() == (int)KeyCode::Enter)
                m_IsSkipping = true;

            return false;
        });
    }

    void Director::OnEvent(const SceneEntered& entered) {
        m_Labels.clear();
        m_Arrow = {};
        AddPanel(entered.Scene);
        if (entered.Entry.Reason == EntryReason::Load)
            m_Loads = std::max(m_Loads - 1, 0);

        Entity hero = entered.Scene.FindPersistent(Str::Hero), companion = entered.Scene.FindPersistent(Str::Friend);
        if (hero && companion && entered.Entry.Reason != EntryReason::Load)
            Place(companion, GetPlace(hero) + Vec2f(Scenes::GetCurrentName() == Str::Cave ? FriendDistance : -FriendDistance, 0.0f));
    }

    void Director::OnEvent(const SaveFinished& finished) {
        m_Saves[finished.Slot] = finished.Worked;
    }

    static Entity AddOverlay(Scene& scene, const std::string& name) {
        Entity overlay = scene.CreateEntity(name);
        overlay.AddComponent<ScreenOverlayComponent>();
        overlay.AddComponent<SpriteRendererComponent>(Dark).SortLayer = PanelLayer;

        return overlay;
    }

    static Entity AddOverlayText(Scene& scene, const std::string& name, float size, const Vec4f& color) {
        Entity overlay = scene.CreateEntity(name);
        overlay.AddComponent<ScreenOverlayComponent>();

        auto& text = overlay.AddComponent<TextComponent>("", size);
        text.Color = color;
        text.SortLayer = PanelLayer + 1;

        return overlay;
    }

    void Director::AddPanel(Scene& scene) {
        m_Panel = AddOverlay(scene, "Panel");
        m_Title = AddOverlayText(scene, "Panel Title", 26.0f, Yellow);
        m_Text = AddOverlayText(scene, "Panel Text", 22.0f, White);
        m_Code = AddOverlayText(scene, "Panel Code", 20.0f, Green);
        m_Help = AddOverlayText(scene, "Panel Help", 15.0f, Gray);

        m_ProofsBack = AddOverlay(scene, "Proofs Back");
        m_ProofsText = AddOverlayText(scene, "Proofs", 18.0f, White);
        m_ProofsText.GetComponent<TextComponent>().RichText = true;

        ShowPanel();
    }

    static void Stretch(Entity overlay, const Vec2f& corner, const Vec2f& size) {
        auto& transform = overlay.GetComponent<TransformComponent>();
        transform.Translation = { corner.X + size.X * 0.5f, corner.Y + size.Y * 0.5f, 0.0f };
        transform.Scale = { size.X, size.Y, 1.0f };
    }

    void Director::ShowPanel() {
        const Ref<Window> window = Application::Get()->GetWindow();
        const Vec2f size = { (float)window->GetWidth(), (float)window->GetHeight() };
        const Words& words = m_Steps[m_Current].Shown;

        Stretch(m_Panel, { 0.0f, 0.0f }, { size.X, PanelHeight });
        Place(m_Title, { 24.0f, PanelHeight - 36.0f });
        Place(m_Text, { 24.0f, PanelHeight - 70.0f });
        Place(m_Code, { 24.0f, 20.0f });
        Place(m_Help, { size.X - 250.0f, PanelHeight - 28.0f });

        m_Title.GetComponent<TextComponent>().Text = words.Title;
        m_Text.GetComponent<TextComponent>().Text = words.Text;
        m_Text.GetComponent<TextComponent>().MaxWidth = size.X - 48.0f;
        m_Code.GetComponent<TextComponent>().Text = words.Code;
        m_Help.GetComponent<TextComponent>().Text = m_IsPaused ? "PAUSED.  Space: go on" : "Space: pause   Enter: skip";

        ShowProofs(size);
    }

    void Director::ShowProofs(const Vec2f& windowSize) {
        const Progress all = GetProgressAfterThis();
        std::string lines = std::to_string(all.Yes) + " YES,  " + std::to_string(all.No) + " NO\n";
        size_t count = 1;
        for (size_t i = 0; i < m_Proofs.size(); i++) {
            const Proof& proof = m_Proofs[i];
            if (proof.IsTrue && i + ShownProofs < m_Proofs.size())
                continue;

            lines += (proof.IsTrue ? "[color=#8CF28C]YES[/color]  " : "[color=#FF6666]NO[/color]  ") + proof.Text + "\n";
            count++;
        }

        const float height = count * ProofHeight + 14.0f;
        Stretch(m_ProofsBack, { windowSize.X - ProofsWidth, windowSize.Y - height }, { ProofsWidth, height });
        Place(m_ProofsText, { windowSize.X - ProofsWidth + 16.0f, windowSize.Y - 26.0f });
        m_ProofsText.GetComponent<TextComponent>().Text = lines;
    }

    static std::string GetLabelText(Entity entity) {
        constexpr size_t ShownIDLetters = 4;
        const std::string id = GetIDText(entity);
        std::string text = entity.GetName() + "  " + id.substr(id.size() - ShownIDLetters);
        if (entity.HasComponent<Hits>())
            text += "  " + std::to_string(entity.GetComponent<Hits>().Left) + " of 3";

        return text;
    }

    void Director::ShowLabels(Scene& scene) {
        std::vector<Entity> things;
        for (entt::entity handle : scene.GetView<SpriteRendererComponent>()) {
            Entity entity(handle, &scene);
            if (entity.GetComponent<SpriteRendererComponent>().Sprite.Get())
                things.push_back(entity);
        }
        if (things.size() > MostLabels)
            things.clear();

        for (auto label = m_Labels.begin(); label != m_Labels.end();) {
            if (Entity(label->first, &scene).IsValid()) {
                ++label;
                continue;
            }

            scene.RemoveEntity(label->second.Back);
            scene.RemoveEntity(label->second.Text);
            label = m_Labels.erase(label);
        }

        for (Entity thing : things) {
            Label& label = m_Labels[thing];
            if (!label.Text) {
                label.Back = scene.CreateEntity("Label Back");
                label.Back.AddComponent<SpriteRendererComponent>(Dark).SortLayer = LabelLayer;

                label.Text = scene.CreateEntity("Label");
                auto& text = label.Text.AddComponent<TextComponent>("", 0.27f);
                text.Align = TextAlign::Center;
                text.SortLayer = LabelLayer + 1;
            }

            const std::string text = GetLabelText(thing);
            const Vec2f place = GetPlace(thing) + Vec2f(0.0f, thing.GetParent() ? 1.05f : -0.4f);
            Place(label.Text, place);
            label.Text.GetComponent<TextComponent>().Text = text;

            Place(label.Back, place + Vec2f(0.0f, 0.09f));
            label.Back.GetComponent<TransformComponent>().Scale = { text.size() * 0.14f + 0.2f, 0.36f, 1.0f };
        }
    }

    void Director::ShowArrow(Scene& scene) {
        if (!m_Arrow) {
            m_Arrow = scene.CreateEntity("Arrow");
            auto& text = m_Arrow.AddComponent<TextComponent>("V", 0.9f);
            text.Align = TextAlign::Center;
            text.Color = Yellow;
            text.SortLayer = LabelLayer + 2;
        }

        Entity found = m_PointsAt.empty() ? Entity() : FindPersistent(m_PointsAt);
        m_Arrow.GetComponent<TextComponent>().Hidden = !found;
        if (found)
            Place(m_Arrow, GetPlace(found) + Vec2f(0.0f, 1.2f + 0.15f * std::sin(m_StepTime * 6.0f)));
    }

    ProjectSettings GetProject() {
        ProjectSettings project = ProjectSettings::Load(FourWilds::ProjectFile);
        project.Scenes = { { Str::Field, BuildField }, { Str::Cave, BuildCave } };
        project.StartScene = Scenes::GetID(Str::Field);
        project.PlayerFolder = PlayerFolder;
        if (GetProgress().Step > 0)
            project.StartSave = Str::Demo;

        return project;
    }
}
