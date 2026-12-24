#include <doctest/doctest.h>

#include <Thane.h>

using namespace Thane;

namespace {
    constexpr float Step = 1.0f / 60.0f;

    std::string s_Called;

    class Nothing : public ScriptableEntity {};

    class PrivateUpdate : public ScriptableEntity {
        void OnUpdate(float) override {}
    };

    class ProtectedStep : public ScriptableEntity {
    protected:
        void OnFixedUpdate(float) override { s_Called += "step "; }
    };

    class PublicBoth : public ScriptableEntity {
    public:
        void OnUpdate(float) override {}
        void OnFixedUpdate(float) override {}
    };

    class Child : public ProtectedStep {};
    class ChildOfNothing : public Nothing {};

    class Letter : public ScriptableEntity {
    public:
        char Name = '?';

    protected:
        void OnFixedUpdate(float) override { s_Called += Name; }
    };

    struct Wake {};
    struct Rest {};

    class Sleeper : public ScriptableEntity {
    protected:
        void OnCreate() override {
            StopUpdates();
            Listen<Wake>([this] { s_Called += "wake "; StartUpdates(); });
            Listen<Rest>([this] { s_Called += "rest "; StopUpdates(); });
        }

        void OnDestroy() override {
            StartUpdates();
            s_Called += "destroyed ";
        }

        void OnFixedUpdate(float) override { s_Called += "step "; }
        void OnUpdate(float) override { s_Called += "frame "; }
    };

    class StopsInStep : public Sleeper {
    protected:
        void OnFixedUpdate(float) override {
            StopUpdates();
            s_Called += "last ";
        }
    };

    class StopsWhenMade : public ScriptableEntity {
    public:
        StopsWhenMade() { StopUpdates(); }

    protected:
        void OnFixedUpdate(float) override { s_Called += "step "; }
    };

    class SendsRest : public ScriptableEntity {
    protected:
        void OnFixedUpdate(float) override { Events::Send(Rest()); }
    };

    Ref<Scene> NewScene() {
        s_Called = "";
        return CreateRef<Scene>(RenderPassSpecification());
    }

    Entity AddLetter(const Ref<Scene>& scene, char name) {
        Entity entity = scene->CreateEntity("Letter");
        entity.AddComponent<NativeScriptComponent>().Bind<Letter>();
        scene->OnFixedUpdateRuntime(Step);
        entity.GetComponent<NativeScriptComponent>().Get<Letter>()->Name = name;
        return entity;
    }
}

TEST_SUITE("Sleeping scripts") {
    TEST_CASE("The engine sees which update functions a script has") {
        CHECK_FALSE(ScriptTypes::HasUpdate<Nothing>());
        CHECK_FALSE(ScriptTypes::HasFixedUpdate<Nothing>());
        CHECK_FALSE(ScriptTypes::HasUpdate<ChildOfNothing>());

        CHECK(ScriptTypes::HasUpdate<PrivateUpdate>());
        CHECK_FALSE(ScriptTypes::HasFixedUpdate<PrivateUpdate>());

        CHECK(ScriptTypes::HasFixedUpdate<ProtectedStep>());
        CHECK_FALSE(ScriptTypes::HasUpdate<ProtectedStep>());
        CHECK(ScriptTypes::HasFixedUpdate<Child>());
        CHECK_FALSE(ScriptTypes::HasUpdate<Child>());

        CHECK(ScriptTypes::HasUpdate<PublicBoth>());
        CHECK(ScriptTypes::HasFixedUpdate<PublicBoth>());
    }

    TEST_CASE("Scripts update in the order they started, also after one is removed") {
        Ref<Scene> scene = NewScene();
        scene->OnPlay();

        AddLetter(scene, 'a');
        Entity b = AddLetter(scene, 'b');
        AddLetter(scene, 'c');

        s_Called = "";
        scene->OnFixedUpdateRuntime(Step);
        CHECK(s_Called == "abc");

        scene->RemoveEntity(b);
        AddLetter(scene, 'd');

        s_Called = "";
        scene->OnFixedUpdateRuntime(Step);
        CHECK(s_Called == "acd");
    }

    TEST_CASE("A stopped script still hears events, and one can start it again") {
        Ref<Scene> scene = NewScene();
        Entity entity = scene->CreateEntity("Sleeper");
        entity.AddComponent<NativeScriptComponent>().Bind<Sleeper>();
        scene->OnPlay();

        scene->OnFixedUpdateRuntime(Step);
        scene->OnFixedUpdateRuntime(Step);
        CHECK(s_Called == "");

        Events::Send(Wake());
        scene->OnFixedUpdateRuntime(Step);
        scene->OnFixedUpdateRuntime(Step);
        CHECK(s_Called == "wake step step ");

        s_Called = "";
        Events::Send(Rest());
        Events::Send(Wake());
        Events::Send(Rest());
        scene->OnFixedUpdateRuntime(Step);
        CHECK(s_Called == "rest wake rest ");

        s_Called = "";
        scene->RemoveEntity(entity);
        scene->OnFixedUpdateRuntime(Step);
        CHECK(s_Called == "destroyed ");
    }

    TEST_CASE("A script that stops in its step finishes that step") {
        Ref<Scene> scene = NewScene();
        scene->CreateEntity("Sleeper").AddComponent<NativeScriptComponent>().Bind<StopsInStep>();
        scene->OnPlay();

        Events::Send(Wake());
        scene->OnFixedUpdateRuntime(Step);
        scene->OnFixedUpdateRuntime(Step);
        CHECK(s_Called == "wake last ");
    }

    TEST_CASE("A script can stop its updates in its constructor") {
        Ref<Scene> scene = NewScene();
        scene->CreateEntity("Sleeper").AddComponent<NativeScriptComponent>().Bind<StopsWhenMade>();
        scene->OnPlay();

        scene->OnFixedUpdateRuntime(Step);
        CHECK(s_Called == "");
    }

    TEST_CASE("Stopping is for one script, and it keeps its place in the order") {
        Ref<Scene> scene = NewScene();
        scene->CreateEntity("Both").AddComponent<NativeScriptComponent>().Bind<SendsRest>().Bind<Sleeper>();
        scene->OnPlay();
        AddLetter(scene, 'a');

        Events::Send(Wake());
        s_Called = "";
        scene->OnFixedUpdateRuntime(Step);
        CHECK(s_Called == "rest a");

        s_Called = "";
        scene->OnFixedUpdateRuntime(Step);
        CHECK(s_Called == "rest a");
    }

    TEST_CASE("A script starts whenever and however it is added") {
        ScriptTypes::Register<ProtectedStep>("ProtectedStep");

        Ref<Scene> scene = NewScene();
        Entity entity = scene->CreateEntity("Walker");
        auto& scripts = entity.AddComponent<NativeScriptComponent>();
        scene->OnPlay();
        scene->OnFixedUpdateRuntime(Step);
        CHECK(s_Called == "");

        scripts.Bind("ProtectedStep");
        scene->OnFixedUpdateRuntime(Step);
        CHECK(s_Called == "step ");

        NativeScriptComponent ready;
        ready.Bind<ProtectedStep>();
        scene->OnFixedUpdateRuntime(Step);

        s_Called = "";
        scene->CreateEntity("Walker").AddComponent<NativeScriptComponent>(ready);
        scene->OnFixedUpdateRuntime(Step);
        CHECK(s_Called == "step step ");

        scene->OnStop();
        s_Called = "";
        scene->OnPlay();
        scene->OnFixedUpdateRuntime(Step);
        CHECK(s_Called == "step step ");
    }
}
