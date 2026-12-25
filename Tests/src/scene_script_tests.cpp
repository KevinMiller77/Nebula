#include <doctest/doctest.h>

#include <Thane.h>

using namespace Thane;

namespace {
    struct Counts {
        int Created = 0;
        int Updated = 0;
        int Destroyed = 0;
        int Deleted = 0;
    };

    Counts s_Counts;

    class Counter : public NativeScript {
    public:
        ~Counter() override { s_Counts.Deleted++; }

    protected:
        void OnCreate() override { s_Counts.Created++; }
        void OnFixedUpdate(float dt) override { s_Counts.Updated++; }

        void OnDestroy() override {
            s_Counts.Destroyed++;
            CHECK(GetEntity().GetName().rfind("Counter", 0) == 0);
        }
    };

    class FrameCounter : public NativeScript {
    protected:
        void OnUpdate(float ts) override { s_Counts.Updated++; }
    };

    class Spawner : public NativeScript {
    protected:
        void OnFixedUpdate(float dt) override {
            for (int i = 0; i < 100; i++)
                GetScene()->CreateEntity("Counter").AddComponent<NativeScriptComponent>().Bind<Counter>();
        }
    };

    Entity s_Target;

    class Remover : public NativeScript {
    protected:
        void OnFixedUpdate(float dt) override {
            GetScene()->RemoveEntity(s_Target);
            m_StillAlive = true;
        }

        void OnDestroy() override {
            GetScene()->RemoveEntity(s_Target);
        }

    private:
        bool m_StillAlive = false;
    };

    Ref<Scene> NewScene() {
        s_Counts = {};
        return CreateRef<Scene>(RenderPassSpecification());
    }

    class SelfRemover : public NativeScript {
    protected:
        void OnFixedUpdate(float dt) override {
            GetScene()->RemoveEntity(GetEntity());
        }
    };

    template<typename T>
    Entity AddScripted(const Ref<Scene>& scene, const std::string& name = "Counter") {
        Entity entity = scene->CreateEntity(name);
        entity.AddComponent<NativeScriptComponent>().Bind<T>();

        return entity;
    }
}

TEST_SUITE("Scene scripts") {
    TEST_CASE("A script knows its entity and scene") {
        Ref<Scene> scene = NewScene();
        Entity entity = AddScripted<SelfRemover>(scene);
        Entity other = scene->CreateEntity();
        scene->OnPlay();

        scene->OnFixedUpdateRuntime(0.1f);
        CHECK_FALSE(entity.IsValid());
        CHECK(other.IsValid());
    }

    TEST_CASE("An entity gives its script, or null") {
        Ref<Scene> scene = NewScene();
        Entity entity = scene->CreateEntity("Counter");
        CHECK_FALSE(Entity().GetScript<Counter>());
        CHECK_FALSE(entity.GetScript<Counter>());

        entity.AddComponent<NativeScriptComponent>().Bind<Counter>();
        CHECK_FALSE(entity.GetScript<Counter>());

        scene->OnPlay();
        CHECK(entity.GetScript<Counter>());
        CHECK_FALSE(entity.GetScript<Spawner>());

        scene->RemoveEntity(entity);
        CHECK_FALSE(entity.GetScript<Counter>());
    }

    TEST_CASE("A script runs from play to stop") {
        Ref<Scene> scene = NewScene();
        AddScripted<Counter>(scene);
        scene->OnFixedUpdateRuntime(0.1f);
        CHECK(s_Counts.Created == 0);

        scene->OnPlay();
        scene->OnFixedUpdateRuntime(0.1f);
        CHECK(s_Counts.Created == 1);
        CHECK(s_Counts.Updated == 1);

        scene->OnStop();
        CHECK(s_Counts.Destroyed == 1);
        CHECK(s_Counts.Deleted == 1);

        scene->OnPlay();
        CHECK(s_Counts.Created == 2);
    }

    TEST_CASE("A script added while playing starts on the next update") {
        Ref<Scene> scene = NewScene();
        scene->OnPlay();
        AddScripted<Counter>(scene);

        scene->OnFixedUpdateRuntime(0.1f);
        scene->OnFixedUpdateRuntime(0.1f);
        CHECK(s_Counts.Created == 1);
        CHECK(s_Counts.Updated == 2);
    }

    TEST_CASE("Removing an entity, its parent or its scripts ends the script") {
        Ref<Scene> scene = NewScene();
        Entity alone = AddScripted<Counter>(scene);
        Entity parent = scene->CreateEntity("Parent");
        AddScripted<Counter>(scene).SetParent(parent);
        Entity stripped = AddScripted<Counter>(scene);
        scene->OnPlay();

        scene->RemoveEntity(alone);
        CHECK(s_Counts.Destroyed == 1);

        scene->RemoveEntity(parent);
        CHECK(s_Counts.Destroyed == 2);

        stripped.RemoveComponent<NativeScriptComponent>();
        CHECK(s_Counts.Destroyed == 3);
        CHECK(s_Counts.Deleted == 3);
    }

    TEST_CASE("A script can add entities while scripts run") {
        Ref<Scene> scene = NewScene();
        AddScripted<Spawner>(scene, "Spawner");
        scene->OnPlay();

        scene->OnFixedUpdateRuntime(0.1f);
        CHECK(s_Counts.Created == 100);
        CHECK(s_Counts.Updated == 0);

        scene->OnFixedUpdateRuntime(0.1f);
        CHECK(s_Counts.Updated == 100);
    }

    TEST_CASE("A script can remove itself or an entity that hasn't run yet") {
        Ref<Scene> scene = NewScene();
        s_Target = AddScripted<Remover>(scene, "Remover");
        scene->OnPlay();
        scene->OnFixedUpdateRuntime(0.1f);
        CHECK_FALSE(s_Target.IsValid());

        // Whichever of these runs first, the target never runs after it is gone
        s_Target = AddScripted<Counter>(scene);
        AddScripted<Remover>(scene, "Remover");
        scene->OnFixedUpdateRuntime(0.1f);
        CHECK(s_Counts.Updated <= 1);
        CHECK(s_Counts.Deleted == 1);
        scene->OnFixedUpdateRuntime(0.1f);
        CHECK(s_Counts.Updated <= 1);
    }

    TEST_CASE("A scene that goes away stops its scripts") {
        Ref<Scene> scene = NewScene();
        AddScripted<Counter>(scene);
        scene->OnPlay();

        scene = nullptr;
        CHECK(s_Counts.Destroyed == 1);
        CHECK(s_Counts.Deleted == 1);
    }

    TEST_CASE("A scene updates without a window or a renderer") {
        Ref<Scene> scene = NewScene();
        AddScripted<FrameCounter>(scene);
        scene->CreateEntity("Camera").AddComponent<CameraComponent>();
        scene->OnPlay();

        scene->OnUpdateRuntime(0.1f);
        scene->OnUpdateRuntime(0.1f);
        CHECK(s_Counts.Updated == 2);
    }

    TEST_CASE("A registered script can be added by name") {
        ScriptTypes::Register<Counter>("Counter");
        CHECK(ScriptTypes::GetName<Counter>() == "Counter");
        CHECK(ScriptTypes::GetName<Spawner>().empty());

        ScriptTypes::Register<Spawner>("Counter");
        CHECK(ScriptTypes::GetName<Spawner>().empty());

        Ref<Scene> scene = NewScene();
        Entity entity = scene->CreateEntity("Counter");
        auto& scripts = entity.AddComponent<NativeScriptComponent>().Bind("Counter").Bind("Unknown").Scripts;
        CHECK(scripts[1].Name == "Unknown");

        scene->OnPlay();
        scene->OnFixedUpdateRuntime(0.1f);
        CHECK(s_Counts.Created == 1);
        CHECK(s_Counts.Updated == 1);
    }
}
