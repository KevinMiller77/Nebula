#include <doctest/doctest.h>

#include <Thane.h>

using namespace Thane;

namespace {
    struct Hit {
        int Damage = 1;
    };

    struct Healed {};

    struct Counts {
        int Heard = 0;
        int Deleted = 0;
    };

    Counts s_Counts;
    Entity s_Target;

    class Fighter : public ScriptableEntity {
    public:
        ~Fighter() override { s_Counts.Deleted++; }

        Listener Handle;

    protected:
        void OnCreate() override {
            Handle = Listen(&Fighter::OnHit);
            Listen<Healed>(&Fighter::Rest);
        }

        virtual void OnHit(const Hit& hit) { s_Counts.Heard += hit.Damage; }

    private:
        void Rest() { s_Counts.Heard += 100; }
    };

    class Boxer : public Fighter {
    protected:
        void OnHit(const Hit& hit) override { s_Counts.Heard += 10 * hit.Damage; }
    };

    class WithFunctions : public ScriptableEntity {
    protected:
        void OnCreate() override {
            Listen([this](const Hit& hit) { m_Damage += hit.Damage; });
            Listen<Healed>([this] { s_Counts.Heard = m_Damage; });
        }

    private:
        int m_Damage = 0;
    };

    class RemovesTarget : public Fighter {
    protected:
        void OnHit(const Hit& hit) override {
            GetScene()->RemoveEntity(s_Target);
            CHECK(s_Counts.Deleted == 0);
            m_Hits++;
            s_Counts.Heard += m_Hits;
        }

    private:
        int m_Hits = 0;
    };

    class Quiet : public ScriptableEntity {
    protected:
        void OnCreate() override { Listen(&Quiet::OnHit); }
        void OnDestroy() override { Events::Send(Hit()); }

    private:
        void OnHit(const Hit&) { s_Counts.Heard++; }
    };

    Ref<Scene> NewScene() {
        s_Counts = {};
        s_Target = {};
        return CreateRef<Scene>(RenderPassSpecification());
    }

    template<typename T>
    Entity Add(const Ref<Scene>& scene) {
        Entity entity = scene->CreateEntity("Fighter");
        entity.AddComponent<NativeScriptComponent>().Bind<T>();
        return entity;
    }
}

TEST_SUITE("Script events") {
    TEST_CASE("A script listens with its own methods") {
        Ref<Scene> scene = NewScene();
        Add<Fighter>(scene);
        Add<Boxer>(scene);
        scene->OnPlay();

        Events::Send(Hit { 2 });
        CHECK(s_Counts.Heard == 22);

        Events::Send(Healed());
        CHECK(s_Counts.Heard == 222);
        scene->OnStop();
    }

    TEST_CASE("A script listens with functions") {
        Ref<Scene> scene = NewScene();
        Add<WithFunctions>(scene);
        scene->OnPlay();

        Events::Send(Hit { 3 });
        Events::Send(Healed());
        CHECK(s_Counts.Heard == 3);
        scene->OnStop();
    }

    TEST_CASE("A script stops listening early, or when it is removed") {
        Ref<Scene> scene = NewScene();
        Entity early = Add<Fighter>(scene);
        Entity removed = Add<Fighter>(scene);
        scene->OnPlay();

        early.GetComponent<NativeScriptComponent>().Get<Fighter>()->Handle.Stop();
        Events::Send(Hit());
        CHECK(s_Counts.Heard == 1);

        scene->RemoveEntity(removed);
        Events::Send(Hit());
        CHECK(s_Counts.Heard == 1);

        scene->OnStop();
        Events::Send(Healed());
        CHECK(s_Counts.Heard == 1);
    }

    TEST_CASE("A script can remove itself while hearing") {
        Ref<Scene> scene = NewScene();
        s_Target = Add<RemovesTarget>(scene);
        scene->OnPlay();

        Events::Send(Hit());
        CHECK(s_Counts.Heard == 1);
        CHECK(s_Counts.Deleted == 1);

        Events::Send(Hit());
        CHECK(s_Counts.Heard == 1);
    }

    TEST_CASE("A script removed by another one doesn't hear the event") {
        Ref<Scene> scene = NewScene();
        Add<RemovesTarget>(scene);
        scene->OnPlay();

        s_Target = Add<Fighter>(scene);
        scene->OnFixedUpdateRuntime(1.0f / 60.0f);

        Events::Send(Hit());
        CHECK(s_Counts.Heard == 1);
        CHECK(s_Counts.Deleted == 1);
    }

    TEST_CASE("A script that is being removed hears nothing") {
        Ref<Scene> scene = NewScene();
        Entity entity = Add<Quiet>(scene);
        scene->OnPlay();

        scene->RemoveEntity(entity);
        CHECK(s_Counts.Heard == 0);
    }
}
