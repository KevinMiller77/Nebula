#include <doctest/doctest.h>

#include <yaml-cpp/yaml.h>

#include <Animation/AnimInstance.h>

using namespace Thane;

namespace {
    Ref<AnimSource> MakeSource() {
        Ref<Flipbook> book = CreateRef<Flipbook>();
        book->AddFrame(Ref<Texture2D>(), 6);

        Ref<AnimSource> source = CreateRef<AnimSource>();
        for (const char* name : { "Idle", "Walk", "Hurt" })
            source->AddSequence(name)->SetFlipbook(book);

        return source;
    }

    YAML::Node Saved(const AnimStateMachine& machine) {
        YAML::Node data;
        machine.Serialize(data);

        return YAML::Load(YAML::Dump(data));
    }
}

TEST_SUITE("AnimStateMachine") {
    TEST_CASE("Every state has a name of its own") {
        AnimStateMachine machine;
        machine.AddState("Idle", "Idle");
        machine.AddState("Idle", "Idle");
        machine.AddState("", "Idle");
        CHECK(machine.GetState(1).Name == "Idle1");
        CHECK(machine.GetState(2).Name == "State");
    }

    TEST_CASE("States follow their conditions") {
        Ref<AnimStateMachine> machine = CreateRef<AnimStateMachine>(MakeSource());
        machine->AddState("Idle", "Idle");
        machine->AddState("Walk", "Walk");
        machine->AddState("Hurt", "Hurt");
        machine->AddTransition("Idle", "Walk").When("Speed", AnimCompare::Greater, 0.1f);
        machine->AddTransition("*", "Hurt").OnTrigger("Hit");
        machine->AddTransition("Hurt", "Idle").AfterSequenceEnds();

        AnimInstance animator(machine);
        animator.Update(0.1f);
        CHECK(animator.GetStateName() == "Idle");

        animator.SetFloat("Speed", 1.0f);
        animator.Update(0.1f);
        CHECK(animator.GetStateName() == "Walk");

        animator.SetTrigger("Hit");
        animator.Update(0.1f);
        CHECK(animator.GetStateName() == "Hurt");

        animator.SetFloat("Speed", 0.0f);
        animator.Update(0.5f);
        animator.Update(0.1f);
        CHECK(animator.GetStateName() == "Idle");
    }

    TEST_CASE("An animator without a state machine stays still") {
        AnimInstance animator { AssetRef<AnimStateMachine>() };
        animator.JumpToState("Idle");
        animator.Update(0.1f);

        CHECK(animator.GetStateName() == "");
        CHECK_FALSE(animator.GetTexture());
    }

    TEST_CASE("Saving keeps everything") {
        Ref<AnimSource> source = MakeSource();
        AnimStateMachine machine(source);
        machine.AddState("Idle", "Idle");
        machine.AddState("Run", "Walk", 1.5f);
        machine.SetEntryState("Run");
        machine.AddTransition("*", "Run").When("Speed", AnimCompare::GreaterEqual, 0.5f).WhenFalse("Tired").OnTrigger("Go").AfterSequenceEnds();
        machine.AddTransition("Run", "Idle").WhenTrue("Tired");

        YAML::Node data = Saved(machine);
        CHECK(data["Source"].as<std::string>() == source->GetID().ToString());

        AnimStateMachine loaded;
        REQUIRE(loaded.Deserialize(data, 1));
        CHECK(loaded.GetEntryState() == 1);
        CHECK(loaded.GetState(1).SequenceName == "Walk");
        CHECK(loaded.GetState(1).PlayRate == 1.5f);
        CHECK(loaded.GetTransitions()[0].From == AnimStateMachine::AnyState);
        CHECK(YAML::Dump(Saved(loaded)["Transitions"]) == YAML::Dump(data["Transitions"]));
    }

    TEST_CASE("A transition from a missing state never runs") {
        Ref<AnimStateMachine> machine = CreateRef<AnimStateMachine>(MakeSource());
        machine->AddState("Idle", "Idle");
        machine->AddState("Walk", "Walk");
        machine->AddTransition("Swim", "Walk");

        AnimInstance animator(machine);
        animator.Update(0.1f);
        CHECK(animator.GetStateName() == "Idle");
        CHECK_FALSE(Saved(*machine)["Transitions"]);
    }

    TEST_CASE("Files that name missing things are refused") {
        AnimStateMachine machine(MakeSource());
        machine.AddState("Idle", "Idle");
        machine.AddTransition("*", "Idle").When("Speed", AnimCompare::Less, 1.0f);
        YAML::Node data = Saved(machine);

        SUBCASE("Entry state") { data["EntryState"] = "Swim"; }
        SUBCASE("From") { data["Transitions"][0]["From"] = "Swim"; }
        SUBCASE("To") { data["Transitions"][0]["To"] = "Swim"; }
        SUBCASE("Condition type") { data["Transitions"][0]["Conditions"][0]["Type"] = "Maybe"; }
        SUBCASE("Comparison") { data["Transitions"][0]["Conditions"][0]["Compare"] = "~"; }

        CHECK_FALSE(AnimStateMachine().Deserialize(data, 1));
    }
}
