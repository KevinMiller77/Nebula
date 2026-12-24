#include <doctest/doctest.h>

#include <Actions/ActionStack.h>

#include "test_keys.h"

using namespace Thane;

namespace {
    const Vec2f s_Down = { 1.0f, 0.0f };
    const Vec2f s_Up = { 0.0f, 0.0f };

    Ref<ActionSet> MakeWorld() {
        Ref<ActionSet> world = CreateRef<ActionSet>();
        world->SetCodeName("World");
        world->Add({ "Move", ActionKind::Axis2D, { TestKeys::WASD, TestKeys::Arrows, GamepadCode::LeftStick } });
        world->Add({ "Attack", { KeyCode::Space, MouseCode::ButtonLeft } });
        world->Add({ "Zoom", ActionKind::Axis, { ActionInput::Axis(KeyCode::Q, KeyCode::E) } });

        return world;
    }

    bool IsHeld(const ActionStack& stack, const std::string& name) {
        return stack.Find(name)->Value != s_Up;
    }
}

TEST_SUITE("ActionStack") {
    TEST_CASE("Keys add up to a value that is never longer than one") {
        ActionStack stack;
        stack.Push(MakeWorld());

        stack.SetInput(KeyCode::W, s_Down);
        CHECK(stack.Find("Move")->Value == Vec2f(0.0f, 1.0f));

        stack.SetInput(KeyCode::Right, s_Down);
        CHECK(stack.Find("Move")->Value.X == doctest::Approx(0.7071f));
        CHECK(stack.Find("Move")->Value.Y == doctest::Approx(0.7071f));

        stack.SetInput(KeyCode::A, s_Down);
        CHECK(stack.Find("Move")->Value == Vec2f(0.0f, 1.0f));

        stack.SetInput(KeyCode::Q, s_Down);
        CHECK(stack.Find("Zoom")->Value == Vec2f(-1.0f, 0.0f));
    }

    TEST_CASE("The stronger of keys and stick wins") {
        ActionStack stack;
        stack.Push(MakeWorld());

        stack.SetInput(GamepadCode::LeftStick, { 0.0f, -0.5f });
        CHECK(stack.Find("Move")->Value == Vec2f(0.0f, -0.5f));

        stack.SetInput(KeyCode::D, s_Down);
        CHECK(stack.Find("Move")->Value == Vec2f(1.0f, 0.0f));
    }

    TEST_CASE("A button is held until its last input is let go") {
        ActionStack stack;
        stack.Push(MakeWorld());

        stack.SetInput(KeyCode::Space, s_Down);
        stack.SetInput(MouseCode::ButtonLeft, s_Down);
        stack.SetInput(KeyCode::Space, s_Up);
        CHECK(IsHeld(stack, "Attack"));

        stack.SetInput(MouseCode::ButtonLeft, s_Up);
        CHECK_FALSE(IsHeld(stack, "Attack"));
    }

    TEST_CASE("A set pushed twice is on once") {
        Ref<ActionSet> world = MakeWorld();

        ActionStack stack;
        stack.Push(world);
        stack.Push(world);
        CHECK(stack.Find("Attack") != nullptr);

        stack.Pop(world);
        stack.Pop(world);
        CHECK(stack.Find("Attack") == nullptr);
    }

    TEST_CASE("Releasing everything means a held key must be pressed again") {
        ActionStack stack;
        stack.Push(MakeWorld());
        stack.SetInput(KeyCode::Space, s_Down);
        stack.SetInput(KeyCode::W, s_Down);

        stack.ReleaseInputs();
        CHECK_FALSE(IsHeld(stack, "Attack"));
        CHECK_FALSE(IsHeld(stack, "Move"));

        stack.SetInput(KeyCode::Space, s_Down);
        CHECK(IsHeld(stack, "Attack"));
    }
}
