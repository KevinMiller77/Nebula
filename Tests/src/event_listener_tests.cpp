#include <doctest/doctest.h>

#include <Thane.h>

using namespace Thane;

namespace {
    struct Knock {
        int Times = 1;
    };

    struct Opened {};

    std::string s_Heard;
    Entity s_Target;

    class Door : public ScriptableEntity, public EventListener<Knock, Opened> {
    protected:
        void OnCreate() override { Events::Send(Knock()); }

        void OnEvent(const Knock& knock) override { s_Heard += "knock" + std::to_string(knock.Times) + " "; }
        void OnEvent(const Opened&) override { s_Heard += "opened "; }
    };

    class LoudDoor : public Door {
    protected:
        using Door::OnEvent;
        void OnEvent(const Knock&) override { s_Heard += "KNOCK "; }
    };

    struct Rung {};

    class DoorWithBell : public Door, public EventListener<Rung> {
    protected:
        using Door::OnEvent;
        void OnEvent(const Rung&) override { s_Heard += "rung "; }
    };

    class Answers : public ScriptableEntity, public EventListener<Knock> {
    protected:
        void OnEvent(const Knock&) override {
            Events::Send(Opened());
            GetScene()->RemoveEntity(s_Target);
            s_Heard += m_Name;
        }

    private:
        std::string m_Name = "a name that is too long to live inside the string ";
    };

    class DoorLayer : public Layer, public EventListener<Knock> {
    public:
        DoorLayer() : Layer("Door") {}

    protected:
        void OnEvent(const Knock&) override { s_Heard += "layer "; }
    };

    Ref<Scene> NewScene() {
        s_Heard = "";
        s_Target = {};
        return CreateRef<Scene>(RenderPassSpecification());
    }

    template<typename T>
    Entity Add(const Ref<Scene>& scene) {
        Entity entity = scene->CreateEntity("Door");
        entity.AddComponent<NativeScriptComponent>().Bind<T>();
        return entity;
    }

    template<typename T>
    std::string HearAll() {
        Ref<Scene> scene = NewScene();
        Add<T>(scene);
        scene->OnPlay();

        Events::Send(Knock { 2 });
        Events::Send(Opened());
        Events::Send(Rung());
        scene->OnStop();

        Events::Send(Knock { 2 });
        return s_Heard;
    }

    static_assert(!std::is_copy_constructible_v<DoorLayer>);
}

TEST_SUITE("EventListener") {
    TEST_CASE("A script hears its list from after OnCreate until it is removed") {
        CHECK(HearAll<Door>() == "knock2 opened ");
    }

    TEST_CASE("A child class can change what it hears, or add to it") {
        CHECK(HearAll<LoudDoor>() == "KNOCK opened ");
        CHECK(HearAll<DoorWithBell>() == "knock2 opened rung ");
    }

    TEST_CASE("Two scripts talk to each other, and one removes itself or the other") {
        Ref<Scene> scene = NewScene();
        Entity answers = Add<Answers>(scene);
        scene->OnPlay();

        s_Target = Add<Door>(scene);
        scene->OnFixedUpdateRuntime(1.0f / 60.0f);
        CHECK(s_Heard == "a name that is too long to live inside the string ");

        s_Heard = "";
        s_Target = answers;
        Add<Door>(scene);
        scene->OnFixedUpdateRuntime(1.0f / 60.0f);
        CHECK(s_Heard == "a name that is too long to live inside the string ");

        s_Heard = "";
        Events::Send(Knock());
        CHECK(s_Heard == "knock1 ");
    }

    TEST_CASE("A layer hears from when it is made until it is destroyed") {
        s_Heard = "";
        {
            DoorLayer layer;
            Events::Send(Knock());
            CHECK(s_Heard == "layer ");
        }

        Events::Send(Knock());
        CHECK(s_Heard == "layer ");
    }
}
