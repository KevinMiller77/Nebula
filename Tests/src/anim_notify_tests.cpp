#include <doctest/doctest.h>

#include <algorithm>
#include <functional>
#include <utility>

#include <Thane.h>

using namespace Thane;

namespace {
    Str( First );
    Str( Step  );
    Str( Swing );

    constexpr float Tick = 0.1f;

    using Heard = std::vector<std::string>;

    Heard s_Heard;
    int s_Deleted = 0;
    std::function<void(Entity own, const std::string& name)> s_OnNotify;

    class NotifyListener : public NativeScript {
    public:
        ~NotifyListener() override { s_Deleted++; }

    protected:
        void OnNotify(const std::string& name) override {
            s_Heard.push_back(GetEntity().GetName() + " " + name);
            if (s_OnNotify)
                s_OnNotify(GetEntity(), name);

            m_Notifies++;
            CHECK(s_Deleted == 0);
        }

    private:
        int m_Notifies = 0;
    };

    class SleepingListener : public NotifyListener {
    protected:
        void OnCreate() override { StopUpdates(); }
    };

    class CreateListener : public NativeScript {
    protected:
        void OnCreate() override { s_Heard.push_back("created " + GetEntity().GetName()); }
    };

    class Spawner : public NativeScript {
    public:
        static inline std::function<void()> Spawn;

    protected:
        void OnUpdate(float) override {
            if (Spawn)
                std::exchange(Spawn, nullptr)();
        }
    };

    class FakeTexture : public Texture2D {
    public:
        uint32_t GetWidth() const override { return 1; }
        uint32_t GetHeight() const override { return 1; }
        std::string GetPath() override { return {}; }
        void* GetRendererID() const override { return nullptr; }
        Mat42f GetTexCoords() const override { return {}; }

        void SetData(const void*, uint32_t) override {}
        void Bind(uint32_t) const override {}

        bool operator==(const Texture& other) const override { return this == &other; }

        Ref<Texture2D> GetSubTexture(int, int, int, int) override { return nullptr; }
    };

    Ref<Flipbook> CreateBook(uint32_t frames) {
        Ref<Flipbook> book = CreateRef<Flipbook>();
        for (uint32_t i = 0; i < frames; i++)
            book->AddFrame(CreateRef<FakeTexture>());

        return book;
    }

    Ref<AnimSequence> CreateSequence(const std::vector<AnimNotify>& notifies, uint32_t frames = 4) {
        Ref<AnimSequence> sequence = CreateRef<AnimSequence>();
        sequence->SetFlipbook(CreateBook(frames));
        sequence->SetFramesPerSecond(1.0f / Tick);
        for (const AnimNotify& notify : notifies)
            sequence->AddNotify(notify.Frame, notify.Name);

        return sequence;
    }

    Ref<AnimStateMachine> CreateMachine(const std::vector<AnimNotify>& notifies) {
        Ref<AnimSet> animSet = CreateRef<AnimSet>();
        animSet->AddSequence("Walk", CreateSequence(notifies));

        Ref<AnimStateMachine> machine = CreateRef<AnimStateMachine>(animSet);
        machine->AddState("Walk", "Walk");

        return machine;
    }

    Ref<AnimStateMachine> CreateSwingAndWalk(const Ref<AnimSequence>& swing, const Ref<AnimSequence>& walk, float swingRate = 1.0f) {
        Ref<AnimSet> animSet = CreateRef<AnimSet>();
        animSet->AddSequence("Swing", swing);
        animSet->AddSequence("Walk", walk);

        Ref<AnimStateMachine> machine = CreateRef<AnimStateMachine>(animSet);
        machine->AddState("Swing", "Swing", swingRate);
        machine->AddState("Walk", "Walk");

        return machine;
    }

    struct Stage {
        Ref<Scene> Area = CreateRef<Scene>(RenderPassSpecification());

        Stage() {
            s_Heard.clear();
            s_Deleted = 0;
            s_OnNotify = nullptr;
            Area->OnPlay();
        }

        template<typename... Scripts>
        Entity Add(const std::string& name, const std::vector<AnimNotify>& notifies) {
            Entity entity = Area->CreateEntity(name);
            entity.AddComponent<SpriteRendererComponent>();
            entity.AddComponent<SpriteAnimatorComponent>(CreateMachine(notifies));
            auto& scripts = entity.AddComponent<NativeScriptComponent>();
            (scripts.Bind<Scripts>(), ...);

            return entity;
        }

        Heard Update(float ts) {
            s_Heard.clear();
            Area->UpdateScriptsAndAnimators(ts);

            return s_Heard;
        }
    };

    Ref<AnimInstance> GetAnimator(Entity entity) { return entity.GetComponent<SpriteAnimatorComponent>().Animator; }
}

TEST_SUITE("Animation notifies") {
    TEST_CASE("Every script of the entity hears it, and no other entity") {
        Stage stage;
        stage.Add<NotifyListener, SleepingListener>("hero", { { 1, Str::Step } });
        stage.Add<NotifyListener>("wolf", {});

        CHECK(stage.Update(Tick * 0.5f).empty());
        CHECK(stage.Update(Tick) == Heard { "hero Step", "hero Step" });
        CHECK(stage.Update(Tick * 0.1f).empty());
    }

    TEST_CASE("The first frame counts, and a long update skips none") {
        Stage stage;
        stage.Add<NotifyListener>("hero", { { 0, Str::First }, { 1, Str::Step }, { 3, Str::Swing } });

        CHECK(stage.Update(Tick * 0.5f) == Heard { "hero First" });
        CHECK(stage.Update(Tick * 4.0f) == Heard { "hero Step", "hero Swing", "hero First" });
    }

    TEST_CASE("A long update skips none of an animation that plays once") {
        Stage stage;
        const std::vector<AnimNotify> notifies = { { 0, Str::First }, { 1, Str::Step }, { 3, Str::Swing } };

        SUBCASE("A state") {
            Entity hero = stage.Add<NotifyListener>("hero", notifies);
            GetAnimator(hero)->GetStateMachine().Get()->GetState(0).Sequence->SetLooping(false);
        }

        SUBCASE("An override") {
            Ref<AnimSequence> swing = CreateSequence(notifies);
            swing->SetLooping(false);
            GetAnimator(stage.Add<NotifyListener>("hero", {}))->PlayOverride(swing);
        }

        CHECK(stage.Update(Tick * 10.5f) == Heard { "hero First", "hero Step", "hero Swing" });
        CHECK(stage.Update(Tick * 10.0f).empty());
    }

    TEST_CASE("An override is heard once, also when its sequence loops") {
        AnimInstance animator(CreateMachine({}));
        animator.PlayOverride(CreateSequence({ { 0, Str::Swing } }));

        animator.Update(Tick * 4.5f);
        CHECK(animator.TakeReachedNotifies() == Heard { Str::Swing });
        CHECK_FALSE(animator.IsOverridePlaying());
    }

    TEST_CASE("A state that waits for its end doesn't start over") {
        Ref<AnimSequence> swing = CreateSequence({ { 0, Str::Swing } }), walk = CreateSequence({ { 0, Str::First } });
        Ref<AnimStateMachine> machine = CreateSwingAndWalk(swing, walk);
        AnimTransition& transition = machine->AddTransition("Swing", "Walk").AfterSequenceEnds();

        AnimInstance animator(machine);
        animator.Update(Tick * 3.5f);
        CHECK(animator.TakeReachedNotifies() == Heard { Str::Swing });

        SUBCASE("The next state follows at once") {
            animator.Update(Tick);
            CHECK(animator.GetTexture() == walk->GetFlipbook(0.0f)->GetTexture(0));
            CHECK(animator.TakeReachedNotifies() == Heard { Str::First });
        }

        SUBCASE("It goes on as long as another condition is missing") {
            transition.WhenTrue("Tired");
            animator.Update(Tick);
            CHECK(animator.GetTexture() == swing->GetFlipbook(0.0f)->GetTexture(0));
            CHECK(animator.TakeReachedNotifies() == Heard { Str::Swing });

            animator.SetBool("Tired", true);
            animator.Update(Tick);
            CHECK(animator.GetStateName() == "Walk");
        }
    }

    TEST_CASE("The first frame doesn't come back when the seconds are rounded") {
        Ref<AnimSequence> swing = CreateSequence({ { 0, Str::Swing } }, 9);
        swing->SetFramesPerSecond(25.0f);

        auto playToTheEnd = [](AnimInstance& animator) {
            for (int i = 0; i < 12; i++)
                animator.Update(0.02f);

            return animator.TakeReachedNotifies();
        };

        SUBCASE("A state") {
            Ref<AnimStateMachine> machine = CreateSwingAndWalk(swing, CreateSequence({ { 0, Str::First } }), 1.5f);
            machine->AddTransition("Swing", "Walk").AfterSequenceEnds();

            AnimInstance animator(machine);
            CHECK(playToTheEnd(animator) == Heard { Str::Swing, Str::First });
            CHECK(animator.GetStateName() == "Walk");
        }

        SUBCASE("An override") {
            AnimInstance animator(CreateMachine({}));
            animator.PlayOverride(swing, 1.5f);

            CHECK(playToTheEnd(animator) == Heard { Str::Swing });
            CHECK_FALSE(animator.IsOverridePlaying());
        }
    }

    TEST_CASE("An entity made in OnUpdate hears its first frame") {
        Stage stage;
        stage.Add<Spawner>("bow", {});
        Spawner::Spawn = [&] { stage.Add<NotifyListener>("arrow", { { 0, Str::First } }); };

        CHECK(stage.Update(Tick * 0.5f) == Heard { "arrow First" });
    }

    TEST_CASE("Removing its own entity is safe, and nothing more is heard") {
        Stage stage;
        Entity hero = stage.Add<NotifyListener, NotifyListener>("hero", { { 0, Str::First }, { 1, Str::Step } });
        stage.Add<NotifyListener>("wolf", { { 0, Str::First } });
        s_OnNotify = [&](Entity own, const std::string&) {
            if (own == hero)
                stage.Area->RemoveEntity(own);
        };

        Heard heard = stage.Update(Tick * 1.5f);
        CHECK(std::count(heard.begin(), heard.end(), "hero First") == 1);
        CHECK(std::count(heard.begin(), heard.end(), "wolf First") == 1);
        CHECK(heard.size() == 2);
        CHECK_FALSE(hero.IsValid());
        CHECK(s_Deleted == 2);
    }

    TEST_CASE("An entity removed by another one hears nothing") {
        Stage stage;
        Entity hero = stage.Add<NotifyListener>("hero", { { 0, Str::First } });
        Entity wolf = stage.Add<NotifyListener>("wolf", { { 0, Str::First } });
        s_OnNotify = [&](Entity own, const std::string&) { stage.Area->RemoveEntity(own == hero ? wolf : hero); };

        CHECK(stage.Update(Tick * 0.5f).size() == 1);
        CHECK(hero.IsValid() != wolf.IsValid());
    }

    TEST_CASE("An entity made in a notify is ready before it is drawn") {
        Stage stage;
        stage.Add<NotifyListener>("hero", { { 0, Str::Swing } });
        Entity arrow;
        s_OnNotify = [&](Entity, const std::string&) { arrow = stage.Add<CreateListener>("arrow", {}); };

        CHECK(stage.Update(Tick * 0.5f) == Heard { "hero Swing", "created arrow" });
        CHECK(arrow.GetComponent<SpriteRendererComponent>().Texture == GetAnimator(arrow)->GetTexture());
    }

    TEST_CASE("An animation started in a notify shows at once and is heard in the next update") {
        Stage stage;
        Entity hero = stage.Add<NotifyListener>("hero", { { 0, Str::First } });
        Ref<AnimSequence> swing = CreateSequence({ { 0, Str::Swing } });
        s_OnNotify = [&](Entity own, const std::string& name) {
            if (name == Str::First)
                GetAnimator(own)->PlayOverride(swing);
        };

        CHECK(stage.Update(Tick * 0.5f) == Heard { "hero First" });
        CHECK(hero.GetComponent<SpriteRendererComponent>().Texture == swing->GetFlipbook(0.0f)->GetTexture(0));
        CHECK(stage.Update(Tick * 0.5f) == Heard { "hero Swing" });
    }

    TEST_CASE("Stopping the scene in a notify ends it") {
        Stage stage;
        stage.Add<NotifyListener, NotifyListener>("hero", { { 0, Str::First }, { 1, Str::Step } });
        s_OnNotify = [&](Entity, const std::string&) { stage.Area->OnStop(); };

        CHECK(stage.Update(Tick * 1.5f).size() == 1);
        CHECK(stage.Update(Tick).empty());
    }
}
