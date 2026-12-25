#include <doctest/doctest.h>

#include <Actions/Actions.h>
#include <Asset/AssetManager.h>
#include <Asset/AssetTypes.h>
#include <Events/WindowEvent.h>
#include <Events/Events.h>
#include <Events/GamepadEvent.h>
#include <Events/KeyEvent.h>
#include <Events/MouseEvent.h>
#include <Utils/FileIO.h>

#include "error_log.h"
#include "temp_folder.h"
#include "test_keys.h"

using namespace Thane;

namespace {
    constexpr float s_Frame = 0.25f;
    constexpr char s_WorldID[] = "11111111-1111-4111-8111-111111111111";

    std::string ToText(const ActionEvent& event) {
        static const char* moments[] = { "started", "ongoing", "triggered", "stopped", "canceled" };
        return event.Name + " " + moments[(int)event.Moment];
    }

    struct Player {
        Player() {
            World->SetCodeName("World");
            World->Add({ "Move", ActionKind::Axis2D, { TestKeys::WASD } });
            World->Add({ "Attack", { KeyCode::Space, MouseCode::ButtonLeft } });
            World->Add({ "Next", { MouseCode::WheelUp } });
            World->Add({ "Zoom", ActionKind::Axis, { MouseCode::Wheel } });

            Menu->SetCodeName("Menu");
            Menu->SetBlocks(ActionBlocks::Everything);

            Actions::Reset();
            Actions::Push(World);
            Actions::Update(s_Frame);
        }

        ~Player() { Actions::Reset(); }

        template<typename EventType, typename... Args>
        void Send(Args... args) {
            EventType event(args...);
            Actions::OnEvent(event);
        }

        void Press(KeyCode key) { Send<KeyPressedEvent>((int)key, 0); }
        void Release(KeyCode key) { Send<KeyReleasedEvent>((int)key); }

        std::vector<std::string> Update() {
            Heard.clear();
            Ongoing = 0;
            Actions::Update(s_Frame);
            return Heard;
        }

        Ref<ActionSet> World = CreateRef<ActionSet>();
        Ref<ActionSet> Menu = CreateRef<ActionSet>();

        std::vector<std::string> Heard;
        int Ongoing = 0;
        ActionEvent Last;

        Listener OnAction = Events::Listen<ActionEvent>([this](const ActionEvent& event) {
            Last = event;
            if (event.Moment == ActionMoment::Ongoing)
                Ongoing++;
            else
                Heard.push_back(ToText(event));
        });
    };

    using Moments = std::vector<std::string>;

    Ref<ActionSet> MakeCamera() {
        Ref<ActionSet> camera = CreateRef<ActionSet>();
        camera->SetCodeName("Camera");
        camera->Add({ "Look", ActionKind::Axis2D, { MouseCode::Move } });

        return camera;
    }

    Ref<ActionSet> MakeCar() {
        Ref<ActionSet> car = CreateRef<ActionSet>();
        car->SetCodeName("Car");
        car->Add({ "Drive", ActionKind::Axis2D, { GamepadCode::LeftStick } });
        car->Add({ "Gas", ActionKind::Axis, { GamepadCode::RightTrigger } });
        car->Add({ "Horn", { GamepadCode::RightTrigger } });
        car->Add({ "Jump", { GamepadCode::South } });

        return car;
    }
}

TEST_SUITE("Actions") {
    TEST_CASE("A press starts and triggers, goes on every frame, and stops when let go") {
        Player player;
        player.Press(KeyCode::Space);
        CHECK(player.Update() == Moments { "Attack started", "Attack triggered" });
        CHECK(player.Ongoing == 1);

        player.Send<KeyPressedEvent>((int)KeyCode::Space, 1);
        CHECK(player.Update().empty());
        CHECK(player.Ongoing == 1);

        player.Release(KeyCode::Space);
        CHECK(player.Update() == Moments { "Attack stopped" });
        CHECK(player.Last.HeldTime == doctest::Approx(2 * s_Frame));
        CHECK(player.Ongoing == 0);
    }

    TEST_CASE("Inputs within one frame are heard in the order they came") {
        Player player;
        player.Press(KeyCode::Space);
        player.Press(KeyCode::D);
        player.Release(KeyCode::Space);

        CHECK(player.Update() == Moments { "Attack started", "Attack triggered", "Move started", "Move triggered", "Attack stopped" });
        CHECK(player.Last.Axis2D == Vec2f(1.0f, 0.0f));
    }

    TEST_CASE("A press that a layer took isn't heard, and a release always is") {
        Player player;
        KeyPressedEvent taken((int)KeyCode::Space, 0);
        taken.Handle();
        Actions::OnEvent(taken);
        CHECK(player.Update().empty());

        player.Press(KeyCode::Space);
        player.Update();
        KeyReleasedEvent released((int)KeyCode::Space);
        released.Handle();
        Actions::OnEvent(released);
        CHECK(player.Update() == Moments { "Attack stopped" });
    }

    TEST_CASE("A menu and a window without focus cancel what is held") {
        Player player;
        player.Press(KeyCode::W);
        player.Press(KeyCode::Space);
        player.Update();

        SUBCASE("Menu") {
            Actions::Push(player.Menu);
            CHECK(player.Update() == Moments { "Move canceled", "Attack canceled" });

            Actions::Pop(player.Menu);
            CHECK(player.Update() == Moments { "Move started", "Move triggered" });
        }

        SUBCASE("Focus") {
            player.Send<WindowLostFocusEvent>();
            player.Release(KeyCode::W);
            CHECK(player.Update() == Moments { "Move canceled", "Attack canceled" });
        }

        SUBCASE("Its set turned off") {
            Actions::Pop(player.World);
            CHECK(player.Update() == Moments { "Move canceled", "Attack canceled" });
        }
    }

    TEST_CASE("A set turned on by a listener counts for the next input of the same frame") {
        Player player;
        Listener pause = Events::Listen<ActionEvent>([&](const ActionEvent& event) {
            if (event.Is("Move") && event.Moment == ActionMoment::Started)
                Actions::Push(player.Menu);
        });

        player.Press(KeyCode::W);
        player.Press(KeyCode::Space);
        CHECK(player.Update() == Moments { "Move started", "Move triggered", "Move canceled" });
    }

    TEST_CASE("Set changes that lead to more set changes all count before the first input") {
        Player player;
        player.Press(KeyCode::E);
        player.Update();

        Ref<ActionSet> boat = CreateRef<ActionSet>();
        boat->Add({ "Row", ActionKind::Axis, { ActionInput::Axis(KeyCode::Q, KeyCode::E) } });

        Listener sink = Events::Listen<ActionEvent>([&](const ActionEvent& event) {
            if (event.Is("Row") && event.Moment == ActionMoment::Started)
                Actions::Pop(boat);
            else if (event.Is("Row") && event.Moment == ActionMoment::Canceled)
                Actions::Push(player.Menu);
        });

        Actions::Push(boat);
        player.Press(KeyCode::Space);
        CHECK(player.Update() == Moments { "Row started", "Row triggered", "Row canceled" });
    }

    TEST_CASE("Listeners that turn a set on and off in a circle are stopped with one error") {
        Player player;
        Listener flicker = Events::Listen<ActionEvent>([&](const ActionEvent& event) {
            if (event.Moment == ActionMoment::Started)
                Actions::Pop(player.World);
            else if (event.Moment == ActionMoment::Canceled)
                Actions::Push(player.World);
        });

        ErrorLog log;
        player.Press(KeyCode::D);
        player.Update();
        REQUIRE(log.Errors.size() == 1);
        CHECK(log.Errors[0].find("circle") != std::string::npos);
    }

    TEST_CASE("A set turned on by a listener of the wheel counts for the next input of the same frame") {
        Player player;
        Listener openMap = Events::Listen<ActionEvent>([&](const ActionEvent& event) {
            if (event.Is("Zoom") && event.Moment == ActionMoment::Started)
                Actions::Push(player.Menu);
        });

        player.Send<MouseScrolledEvent>(0.0f, 0.5f);
        player.Press(KeyCode::Space);
        CHECK(player.Update() == Moments { "Zoom started", "Zoom triggered", "Zoom canceled" });
    }

    TEST_CASE("A menu that closes doesn't hand the last turn of the wheel to the set below") {
        Player player;
        Actions::Push(player.Menu);
        player.Update();

        player.Send<MouseScrolledEvent>(0.0f, 3.0f);
        player.Update();
        Actions::Pop(player.Menu);
        CHECK(player.Update().empty());

        Actions::Push(player.Menu);
        player.Update();
        player.Send<MouseScrolledEvent>(0.0f, 3.0f);
        player.Update();

        Actions::Pop(player.Menu);
        player.Send<MouseScrolledEvent>(0.0f, 0.5f);
        CHECK(player.Update() == Moments { "Zoom started", "Zoom triggered" });
        CHECK(Actions::GetAxis("Zoom") == 0.5f);
    }

    TEST_CASE("The wheel that goes on turning while sets change is one story") {
        Player player;
        player.Send<MouseScrolledEvent>(0.0f, 0.2f);
        player.Update();

        Ref<ActionSet> map = CreateRef<ActionSet>();
        Actions::Push(map);
        player.Send<MouseScrolledEvent>(0.0f, 0.3f);
        CHECK(player.Update().empty());

        Actions::Pop(map);
        CHECK(player.Update() == Moments { "Zoom stopped" });
    }

    TEST_CASE("A set that uses the wheel in any way keeps all of it from the sets below") {
        Player player;
        Ref<ActionSet> map = CreateRef<ActionSet>();
        Moments expected;

        SUBCASE("As an axis") {
            map->Add({ "Scale", ActionKind::Axis, { MouseCode::Wheel } });
            expected = { "Scale started", "Scale triggered" };
        }

        SUBCASE("As a notch") {
            map->Add({ "Closer", { MouseCode::WheelUp } });
            expected = { "Closer started", "Closer triggered", "Closer stopped" };
        }

        Actions::Push(map);
        player.Send<MouseScrolledEvent>(0.0f, 1.0f);
        CHECK(player.Update() == expected);
    }

    TEST_CASE("A notch of the wheel is a press and a release, and small amounts add up to one") {
        Player player;
        player.Send<MouseScrolledEvent>(0.0f, 0.5f);
        CHECK(player.Update() == Moments { "Zoom started", "Zoom triggered" });
        CHECK(player.Last.Axis == 0.5f);
        CHECK(player.Update() == Moments { "Zoom stopped" });

        player.Send<MouseScrolledEvent>(0.0f, 0.5f);
        CHECK(player.Update() == Moments { "Zoom started", "Zoom triggered", "Next started", "Next triggered", "Next stopped" });

        player.Send<MouseScrolledEvent>(0.0f, 1.0f);
        player.Send<MouseScrolledEvent>(0.0f, 2.0f);
        player.Update();
        CHECK(player.Last.Axis == 3.0f);
    }

    TEST_CASE("Asking tells what goes on now") {
        Player player;
        player.Press(KeyCode::W);
        player.Press(KeyCode::Space);
        player.Update();
        player.Update();

        CHECK(Actions::GetAxis2D("Move") == Vec2f(0.0f, 1.0f));
        CHECK(Actions::IsHeld("Attack"));
        CHECK(Actions::GetHeldTime("Attack") == s_Frame);
        CHECK_FALSE(Actions::WasTriggered("Attack"));

        CHECK(Actions::GetAxis2D("Attack") == Vec2f(0.0f, 0.0f));
        CHECK(Actions::GetAxis("Move") == 0.0f);

        player.Release(KeyCode::Space);
        player.Update();
        CHECK(Actions::WasStopped("Attack"));
        CHECK_FALSE(Actions::WasCanceled("Attack"));
        CHECK_FALSE(Actions::IsHeld("Attack"));
        CHECK(Actions::GetHeldTime("Attack") == 0.0f);
    }

    TEST_CASE("A tap is seen by exactly one frame and one step, however they fall") {
        Player player;
        auto countInSteps = [](int steps) {
            int seen = 0;
            for (int i = 0; i < steps; i++) {
                Actions::BeginStep();
                seen += Actions::WasTriggered("Attack");
                Actions::EndStep();
            }
            return seen;
        };

        player.Press(KeyCode::Space);
        player.Release(KeyCode::Space);
        player.Update();
        CHECK(Actions::WasTriggered("Attack"));

        player.Update();
        CHECK_FALSE(Actions::WasTriggered("Attack"));
        CHECK(countInSteps(3) == 1);
        CHECK(countInSteps(1) == 0);
    }

    TEST_CASE("A name no set has is reported once, with the closest one") {
        Player player;
        ErrorLog log;

        Actions::IsHeld("Atack");
        Actions::IsHeld("Attack");
        Actions::IsHeld("Anchor");
        CHECK(log.Errors.empty());

        Ref<ActionSet> boat = CreateRef<ActionSet>();
        boat->Add({ "Anchor", { KeyCode::Q } });
        Actions::AddKnownNames(boat);

        player.Update();
        Actions::IsHeld("Atack");
        player.Update();
        REQUIRE(log.Errors.size() == 1);
        CHECK(log.Errors[0].find("Atack isn't an action. Did you mean Attack?") != std::string::npos);
    }

    TEST_CASE("One name with two kinds is one error, however often its set is turned on") {
        Player player;
        ErrorLog log;

        player.Menu->Add({ "Move", { KeyCode::Enter } });
        Actions::Push(player.Menu);
        player.Update();
        Actions::Pop(player.Menu);
        Actions::Push(player.Menu);
        CHECK(log.Errors.size() == 1);
    }

    TEST_CASE("A stick that barely moves is at rest, and one pushed far enough is all the way") {
        Player player;
        Ref<ActionSet> car = MakeCar();
        Actions::Push(car);

        player.Send<GamepadInputEvent>(0, GamepadCode::LeftStick, Vec2f(0.0f, 0.14f));
        CHECK(player.Update().empty());

        player.Send<GamepadInputEvent>(0, GamepadCode::LeftStick, Vec2f(0.0f, -0.16f));
        CHECK(player.Update() == Moments { "Drive started", "Drive triggered" });
        CHECK(Actions::GetAxis2D("Drive").Y < 0.0f);
        CHECK(Actions::GetAxis2D("Drive").Y > -0.1f);

        player.Send<GamepadInputEvent>(0, GamepadCode::LeftStick, Vec2f(0.9f, 0.0f));
        player.Update();
        CHECK(Actions::GetAxis2D("Drive").X < 1.0f);

        player.Send<GamepadInputEvent>(0, GamepadCode::LeftStick, Vec2f(0.95f, 0.0f));
        player.Update();
        CHECK(Actions::GetAxis2D("Drive") == Vec2f(1.0f, 0.0f));

        player.Send<GamepadInputEvent>(0, GamepadCode::LeftStick, Vec2f(0.05f, 0.05f));
        CHECK(player.Update() == Moments { "Drive stopped" });
    }

    TEST_CASE("A trigger gives its amount to an axis, and presses a button about half way") {
        Player player;
        Ref<ActionSet> car = MakeCar();
        Actions::Push(car);

        player.Send<GamepadInputEvent>(0, GamepadCode::RightTrigger, Vec2f(0.4f, 0.0f));
        CHECK(player.Update() == Moments { "Gas started", "Gas triggered" });
        CHECK(Actions::GetAxis("Gas") > 0.0f);
        CHECK(Actions::GetAxis("Gas") < 0.5f);

        player.Send<GamepadInputEvent>(0, GamepadCode::RightTrigger, Vec2f(0.6f, 0.0f));
        CHECK(player.Update() == Moments { "Horn started", "Horn triggered" });

        player.Send<GamepadInputEvent>(0, GamepadCode::RightTrigger, Vec2f(0.0f, 0.0f));
        CHECK(player.Update() == Moments { "Gas stopped", "Horn stopped" });
    }

    TEST_CASE("A stick moves each of its sides, with a dead zone of its own") {
        Player player;
        Ref<ActionSet> plane = CreateRef<ActionSet>();
        plane->Add({ "Roll", ActionKind::Axis, { GamepadCode::LeftStickX } });
        plane->Add({ "Pitch", ActionKind::Axis, { GamepadCode::LeftStickY } });
        plane->Add({ "Yaw", ActionKind::Axis, { GamepadCode::RightStickX } });
        plane->Add({ "Climb", ActionKind::Axis, { GamepadCode::RightStickY } });
        Actions::Push(plane);

        player.Send<GamepadInputEvent>(0, GamepadCode::LeftStick, Vec2f(0.1f, -0.93f));
        CHECK(player.Update() == Moments { "Pitch started", "Pitch triggered" });
        CHECK(Actions::GetAxis("Pitch") == -1.0f);

        player.Send<GamepadInputEvent>(0, GamepadCode::LeftStick, Vec2f(-0.93f, 0.0f));
        player.Send<GamepadInputEvent>(0, GamepadCode::RightStick, Vec2f(0.93f, 0.93f));
        player.Update();
        CHECK(Actions::GetAxis("Roll") == -1.0f);
        CHECK(Actions::GetAxis("Pitch") == 0.0f);
        CHECK(Actions::GetAxis("Yaw") == 1.0f);
        CHECK(Actions::GetAxis("Climb") == 1.0f);
    }

    TEST_CASE("Each side of the d-pad is a button, and a diagonal is two") {
        Player player;
        Ref<ActionSet> menu = CreateRef<ActionSet>();
        menu->Add({ "Up", { GamepadCode::DPadUp } });
        menu->Add({ "Down", { GamepadCode::DPadDown } });
        menu->Add({ "Left", { GamepadCode::DPadLeft } });
        menu->Add({ "Right", { GamepadCode::DPadRight } });
        Actions::Push(menu);

        player.Send<GamepadInputEvent>(0, GamepadCode::DPad, Vec2f(1.0f, 1.0f));
        CHECK(player.Update() == Moments { "Up started", "Up triggered", "Right started", "Right triggered" });

        player.Send<GamepadInputEvent>(0, GamepadCode::DPad, Vec2f(-1.0f, -1.0f));
        CHECK(player.Update() == Moments { "Up stopped", "Down started", "Down triggered", "Left started", "Left triggered", "Right stopped" });
    }

    TEST_CASE("Moving the mouse gives how far it went in one frame, up as positive") {
        Player player;
        Ref<ActionSet> camera = MakeCamera();
        Actions::Push(camera);

        player.Send<MouseMovedEvent>(Vec2f(100.0f, 100.0f));
        CHECK(player.Update().empty());

        player.Send<MouseMovedEvent>(Vec2f(103.0f, 98.0f));
        player.Send<MouseMovedEvent>(Vec2f(110.0f, 95.0f));
        CHECK(player.Update() == Moments { "Look started", "Look triggered" });
        CHECK(Actions::GetAxis2D("Look") == Vec2f(10.0f, 5.0f));

        CHECK(player.Update() == Moments { "Look stopped" });
        CHECK(Actions::GetAxis2D("Look") == Vec2f(0.0f, 0.0f));
    }

    TEST_CASE("A mouse move that a layer takes, or that happens in another window, isn't made up for later") {
        Player player;
        Ref<ActionSet> camera = MakeCamera();
        Actions::Push(camera);

        player.Send<MouseMovedEvent>(Vec2f(0.0f, 0.0f));
        MouseMovedEvent taken(Vec2f(50.0f, 0.0f));
        taken.Handle();
        Actions::OnEvent(taken);
        CHECK(player.Update().empty());

        player.Send<MouseMovedEvent>(Vec2f(51.0f, 0.0f));
        player.Update();
        CHECK(Actions::GetAxis2D("Look") == Vec2f(1.0f, 0.0f));

        player.Send<WindowLostFocusEvent>();
        player.Update();
        player.Send<MouseMovedEvent>(Vec2f(400.0f, 0.0f));
        player.Send<MouseMovedEvent>(Vec2f(420.0f, 0.0f));
        CHECK(player.Update().empty());

        player.Send<WindowFocusEvent>();
        player.Send<MouseMovedEvent>(Vec2f(500.0f, 0.0f));
        CHECK(player.Update().empty());

        player.Send<MouseMovedEvent>(Vec2f(503.0f, 0.0f));
        player.Update();
        CHECK(Actions::GetAxis2D("Look") == Vec2f(3.0f, 0.0f));
    }

    TEST_CASE("A set turned on by a listener of the mouse counts for the next input of the same frame") {
        Player player;
        Ref<ActionSet> camera = MakeCamera();
        Actions::Push(camera);
        Listener openMenu = Events::Listen<ActionEvent>([&](const ActionEvent& event) {
            if (event.Is("Look") && event.Moment == ActionMoment::Started)
                Actions::Push(player.Menu);
        });

        player.Send<MouseMovedEvent>(Vec2f(0.0f, 0.0f));
        player.Update();

        player.Send<MouseMovedEvent>(Vec2f(9.0f, 0.0f));
        player.Press(KeyCode::Space);
        CHECK(player.Update() == Moments { "Look started", "Look triggered", "Look canceled" });
    }

    TEST_CASE("A menu that closes doesn't hand the last move of the mouse to the set below") {
        Player player;
        Ref<ActionSet> camera = MakeCamera();
        Actions::Push(camera);
        Actions::Push(player.Menu);

        player.Send<MouseMovedEvent>(Vec2f(0.0f, 0.0f));
        player.Send<MouseMovedEvent>(Vec2f(90.0f, 0.0f));
        player.Update();
        Actions::Pop(player.Menu);
        CHECK(player.Update().empty());
    }

    TEST_CASE("Two gamepads drive the same actions") {
        Player player;
        Ref<ActionSet> car = MakeCar();
        Actions::Push(car);

        player.Send<GamepadInputEvent>(0, GamepadCode::South, Vec2f(1.0f, 0.0f));
        CHECK(player.Update() == Moments { "Jump started", "Jump triggered" });

        player.Send<GamepadInputEvent>(1, GamepadCode::South, Vec2f(1.0f, 0.0f));
        player.Send<GamepadInputEvent>(0, GamepadCode::South, Vec2f(0.0f, 0.0f));
        CHECK(player.Update().empty());

        player.Send<GamepadInputEvent>(1, GamepadCode::South, Vec2f(0.0f, 0.0f));
        CHECK(player.Update() == Moments { "Jump stopped" });
    }

    TEST_CASE("Two gamepads can each push a side of their own") {
        Player player;
        Ref<ActionSet> plane = CreateRef<ActionSet>();
        plane->Add({ "Roll", ActionKind::Axis, { GamepadCode::LeftStickX } });
        plane->Add({ "Pitch", ActionKind::Axis, { GamepadCode::LeftStickY } });
        Actions::Push(plane);

        player.Send<GamepadInputEvent>(0, GamepadCode::LeftStick, Vec2f(0.6f, 0.0f));
        player.Send<GamepadInputEvent>(1, GamepadCode::LeftStick, Vec2f(0.0f, 0.7f));
        CHECK(player.Update() == Moments { "Roll started", "Roll triggered", "Pitch started", "Pitch triggered" });
    }

    TEST_CASE("The push that opens a menu doesn't move in it") {
        Player player;
        Ref<ActionSet> world = CreateRef<ActionSet>();
        world->Add({ "Browse", ActionKind::Axis2D, { GamepadCode::DPad } });
        Actions::Push(world);

        player.Menu->Add({ "Up", { GamepadCode::DPadUp } });
        Listener openMenu = Events::Listen<ActionEvent>([&](const ActionEvent& event) {
            if (event.Is("Browse") && event.Moment == ActionMoment::Triggered)
                Actions::Push(player.Menu);
        });

        player.Send<GamepadInputEvent>(0, GamepadCode::DPad, Vec2f(0.0f, 1.0f));
        CHECK(player.Update() == Moments { "Browse started", "Browse triggered", "Browse canceled" });
    }

    TEST_CASE("The gamepad pushed furthest wins") {
        for (int stronger : { 0, 1 }) {
            Player player;
            Ref<ActionSet> car = MakeCar();
            Actions::Push(car);

            player.Send<GamepadInputEvent>(stronger, GamepadCode::LeftStick, Vec2f(0.0f, 1.0f));
            player.Send<GamepadInputEvent>(1 - stronger, GamepadCode::LeftStick, Vec2f(0.5f, 0.0f));
            player.Update();
            CHECK(Actions::GetAxis2D("Drive") == Vec2f(0.0f, 1.0f));
        }
    }

    TEST_CASE("A stick that shakes at the edge of its dead zone moves once") {
        Player player;
        Ref<ActionSet> car = MakeCar();
        Actions::Push(car);

        player.Send<GamepadInputEvent>(0, GamepadCode::LeftStick, Vec2f(0.151f, 0.0f));
        CHECK(player.Update() == Moments { "Drive started", "Drive triggered" });

        for (float push : { 0.149f, 0.151f, 0.11f, 0.16f })
            player.Send<GamepadInputEvent>(0, GamepadCode::LeftStick, Vec2f(push, 0.0f));
        CHECK(player.Update().empty());

        player.Send<GamepadInputEvent>(0, GamepadCode::LeftStick, Vec2f(0.09f, 0.0f));
        CHECK(player.Update() == Moments { "Drive stopped" });
    }

    TEST_CASE("A layer that takes a gamepad input lets it go for the actions, until it has been at rest") {
        Player player;
        Ref<ActionSet> car = MakeCar();
        Actions::Push(car);

        player.Send<GamepadInputEvent>(0, GamepadCode::LeftStick, Vec2f(1.0f, 0.0f));
        player.Update();

        GamepadInputEvent taken(0, GamepadCode::LeftStick, Vec2f(0.0f, 1.0f));
        taken.Handle();
        Actions::OnEvent(taken);
        CHECK(player.Update() == Moments { "Drive stopped" });

        player.Send<GamepadInputEvent>(0, GamepadCode::LeftStick, Vec2f(0.0f, 0.9f));
        CHECK(player.Update().empty());

        player.Send<GamepadInputEvent>(0, GamepadCode::LeftStick, Vec2f(0.0f, 0.0f));
        player.Send<GamepadInputEvent>(0, GamepadCode::LeftStick, Vec2f(0.0f, 0.9f));
        CHECK(player.Update() == Moments { "Drive started", "Drive triggered" });
    }

    TEST_CASE("Losing the focus lets go of every gamepad, and what is still held does nothing") {
        Player player;
        Ref<ActionSet> car = MakeCar();
        Actions::Push(car);

        player.Send<GamepadInputEvent>(0, GamepadCode::South, Vec2f(1.0f, 0.0f));
        player.Update();
        player.Send<WindowLostFocusEvent>();
        CHECK(player.Update() == Moments { "Jump canceled" });

        player.Send<WindowFocusEvent>();
        player.Send<GamepadInputEvent>(1, GamepadCode::South, Vec2f(0.0f, 0.0f));
        player.Send<GamepadInputEvent>(0, GamepadCode::South, Vec2f(0.9f, 0.0f));
        CHECK(player.Update().empty());

        player.Send<GamepadInputEvent>(0, GamepadCode::South, Vec2f(0.0f, 0.0f));
        player.Send<GamepadInputEvent>(0, GamepadCode::South, Vec2f(1.0f, 0.0f));
        CHECK(player.Update() == Moments { "Jump started", "Jump triggered" });
    }

    TEST_CASE("A gamepad does nothing without the focus, nor does what was pressed meanwhile") {
        Player player;
        Ref<ActionSet> car = MakeCar();
        Actions::Push(car);
        player.Send<WindowLostFocusEvent>();

        player.Send<GamepadInputEvent>(0, GamepadCode::South, Vec2f(1.0f, 0.0f));
        player.Send<GamepadInputEvent>(1, GamepadCode::LeftStick, Vec2f(1.0f, 0.0f));
        CHECK(player.Update().empty());

        player.Send<WindowFocusEvent>();
        player.Send<GamepadInputEvent>(0, GamepadCode::South, Vec2f(0.9f, 0.0f));
        player.Send<GamepadInputEvent>(1, GamepadCode::LeftStick, Vec2f(0.0f, 1.0f));
        CHECK(player.Update().empty());

        player.Send<GamepadInputEvent>(0, GamepadCode::South, Vec2f(0.0f, 0.0f));
        player.Send<GamepadInputEvent>(0, GamepadCode::South, Vec2f(1.0f, 0.0f));
        CHECK(player.Update() == Moments { "Jump started", "Jump triggered" });
    }

    TEST_CASE("What is let go without the focus works at once when the window is back") {
        Player player;
        Ref<ActionSet> car = MakeCar();
        Actions::Push(car);
        player.Send<WindowLostFocusEvent>();

        player.Send<GamepadInputEvent>(0, GamepadCode::South, Vec2f(1.0f, 0.0f));
        player.Send<GamepadInputEvent>(0, GamepadCode::South, Vec2f(0.0f, 0.0f));
        player.Send<GamepadInputEvent>(0, GamepadCode::LeftStick, Vec2f(1.0f, 0.0f));
        player.Send<GamepadInputEvent>(0, GamepadCode::LeftStick, Vec2f(0.12f, 0.0f));
        player.Send<WindowFocusEvent>();
        CHECK(player.Update().empty());

        player.Send<GamepadInputEvent>(0, GamepadCode::South, Vec2f(1.0f, 0.0f));
        CHECK(player.Update() == Moments { "Jump started", "Jump triggered" });

        player.Send<GamepadInputEvent>(0, GamepadCode::LeftStick, Vec2f(1.0f, 0.0f));
        CHECK(player.Update() == Moments { "Drive started", "Drive triggered" });
    }

    TEST_CASE("The device used last is known, and a change is told before the action hears of it") {
        Player player;
        Actions::Push(MakeCar());
        player.Update();
        CHECK(Actions::GetDevice() == InputDevice::KeyboardAndMouse);

        std::vector<int> gamepads;
        Listener onChange = Events::Listen<DeviceChanged>([&](const DeviceChanged& change) {
            CHECK(Actions::GetDevice() == change.Device);
            CHECK(player.Heard.empty());
            gamepads.push_back(change.Device == InputDevice::Gamepad ? change.Gamepad : -1);
        });

        player.Send<GamepadInputEvent>(3, GamepadCode::South, Vec2f(1.0f, 0.0f));
        CHECK(player.Update() == Moments { "Jump started", "Jump triggered" });
        CHECK(gamepads == std::vector<int> { 3 });

        player.Press(KeyCode::Space);
        player.Update();
        CHECK(Actions::GetDevice() == InputDevice::KeyboardAndMouse);
        CHECK(gamepads == std::vector<int> { 3, -1 });

        player.Send<GamepadInputEvent>(3, GamepadCode::South, Vec2f(0.0f, 0.0f));
        player.Release(KeyCode::Space);
        player.Send<MouseMovedEvent>(Vec2f(5.0f, 5.0f));
        player.Update();
        CHECK(gamepads.size() == 2);

        for (int gamepad : { 3, 4, 4 }) {
            player.Send<GamepadInputEvent>(gamepad, GamepadCode::East, Vec2f(1.0f, 0.0f));
            player.Send<GamepadInputEvent>(gamepad, GamepadCode::East, Vec2f(0.0f, 0.0f));
            player.Update();
        }
        CHECK(gamepads == std::vector<int> { 3, -1, 3, 4 });

        player.Send<KeyPressedEvent>((int)KeyCode::Space, 1);
        player.Update();
        CHECK(gamepads.size() == 4);

        player.Send<MouseScrolledEvent>(0.0f, 0.0f);
        player.Update();
        CHECK(gamepads.size() == 4);

        player.Send<MouseScrolledEvent>(0.0f, 1.0f);
        player.Update();
        CHECK(gamepads == std::vector<int> { 3, -1, 3, 4, -1 });

        player.Send<GamepadInputEvent>(4, GamepadCode::East, Vec2f(1.0f, 0.0f));
        player.Update();
        player.Send<MouseButtonPressedEvent>(MouseCode::ButtonLeft);
        player.Update();
        CHECK(gamepads == std::vector<int> { 3, -1, 3, 4, -1, 4, -1 });
    }

    TEST_CASE("A stick counts as used when it is pushed, not while it is held or barely moves") {
        Player player;
        auto push = [&](float amount) {
            player.Send<GamepadInputEvent>(0, GamepadCode::LeftStick, Vec2f(amount, 0.0f));
            player.Update();
            return Actions::GetDevice() == InputDevice::Gamepad;
        };

        CHECK_FALSE(push(0.14f));
        CHECK(push(0.5f));

        player.Press(KeyCode::Space);
        CHECK_FALSE(push(0.6f));
        CHECK_FALSE(push(0.12f));
        CHECK_FALSE(push(0.6f));
        CHECK_FALSE(push(0.0f));
        CHECK(push(0.6f));
    }

    TEST_CASE("A gamepad that isn't heard doesn't change the device, and one that a layer takes does") {
        Player player;
        Actions::SetFocus(false);
        player.Send<GamepadInputEvent>(0, GamepadCode::South, Vec2f(1.0f, 0.0f));
        player.Update();
        Actions::SetFocus(true);
        player.Send<GamepadInputEvent>(0, GamepadCode::South, Vec2f(0.9f, 0.0f));
        player.Update();
        CHECK(Actions::GetDevice() == InputDevice::KeyboardAndMouse);

        GamepadInputEvent taken(0, GamepadCode::East, Vec2f(1.0f, 0.0f));
        taken.Handle();
        Actions::OnEvent(taken);
        player.Update();
        CHECK(Actions::GetDevice() == InputDevice::Gamepad);
    }

    TEST_CASE("A lost gamepad cancels what it held, then tells the game") {
        Player player;
        Actions::Push(MakeCar());
        player.Update();

        int losses = 0;
        Listener onLoss = Events::Listen<DeviceLost>([&](const DeviceLost& loss) {
            CHECK(player.Heard == Moments { "Jump canceled", "Drive canceled" });
            CHECK(loss.Gamepad == 2);
            CHECK(loss.WasInUse);
            CHECK(Actions::GetDevice() == InputDevice::KeyboardAndMouse);
            losses++;
        });

        player.Send<GamepadInputEvent>(2, GamepadCode::South, Vec2f(1.0f, 0.0f));
        player.Send<GamepadInputEvent>(2, GamepadCode::LeftStick, Vec2f(1.0f, 0.0f));
        player.Update();

        player.Send<GamepadLostEvent>(2);
        player.Send<GamepadInputEvent>(2, GamepadCode::South, Vec2f(0.0f, 0.0f));
        player.Send<GamepadInputEvent>(2, GamepadCode::LeftStick, Vec2f(0.0f, 0.0f));
        CHECK(player.Update() == Moments { "Jump canceled", "Drive canceled" });
        CHECK(losses == 1);

        player.Send<GamepadInputEvent>(2, GamepadCode::South, Vec2f(1.0f, 0.0f));
        CHECK(player.Update() == Moments { "Jump started", "Jump triggered" });
    }

    TEST_CASE("Losing a gamepad nobody plays on changes nothing for the other one") {
        Player player;
        Actions::Push(MakeCar());
        player.World->Add({ "Sprint", { GamepadCode::North }, ActionWhen::Toggle() });
        player.World->Add({ "Crouch", { KeyCode::C }, ActionWhen::Toggle() });
        Actions::Pop(player.World);
        Actions::Push(player.World);
        player.Update();

        std::vector<bool> wasInUse;
        Listener onLoss = Events::Listen<DeviceLost>([&](const DeviceLost& loss) { wasInUse.push_back(loss.WasInUse); });

        player.Press(KeyCode::C);
        player.Release(KeyCode::C);
        for (int gamepad : { 1, 0 })
            player.Send<GamepadInputEvent>(gamepad, GamepadCode::South, Vec2f(1.0f, 0.0f));
        player.Send<GamepadInputEvent>(0, GamepadCode::North, Vec2f(1.0f, 0.0f));
        player.Send<GamepadInputEvent>(0, GamepadCode::North, Vec2f(0.0f, 0.0f));
        player.Update();

        player.Send<GamepadLostEvent>(1);
        CHECK(player.Update().empty());
        CHECK(Actions::IsHeld("Jump"));
        CHECK(Actions::IsHeld("Sprint"));

        player.Send<GamepadLostEvent>(0);
        CHECK(player.Update() == Moments { "Jump canceled", "Sprint canceled" });
        CHECK(wasInUse == std::vector<bool> { false, true });
        CHECK(Actions::IsHeld("Crouch"));
    }

    TEST_CASE("A Toggle from a gamepad ends with the last one, also when a key was used after it") {
        Player player;
        player.World->Add({ "Sprint", { GamepadCode::North }, ActionWhen::Toggle() });
        Actions::Pop(player.World);
        Actions::Push(player.World);
        player.Update();

        for (int gamepad : { 0, 1 })
            player.Send<GamepadFoundEvent>(gamepad, GamepadKind::Xbox);
        for (float amount : { 1.0f, 0.0f })
            player.Send<GamepadInputEvent>(0, GamepadCode::North, Vec2f(amount, 0.0f));
        player.Press(KeyCode::E);
        player.Update();

        player.Send<GamepadLostEvent>(0);
        CHECK(player.Update().empty());
        player.Send<GamepadLostEvent>(1);
        CHECK(player.Update() == Moments { "Sprint canceled" });
    }

    TEST_CASE("A gamepad that comes back starts anew, whatever the lost one held") {
        Player player;
        Actions::Push(MakeCar());
        Actions::SetFocus(false);
        player.Send<GamepadInputEvent>(0, GamepadCode::South, Vec2f(1.0f, 0.0f));
        Actions::SetFocus(true);
        player.Update();

        player.Send<GamepadLostEvent>(0);
        player.Send<GamepadInputEvent>(0, GamepadCode::South, Vec2f(1.0f, 0.0f));
        CHECK(player.Update() == Moments { "Jump started", "Jump triggered" });
        CHECK(Actions::GetDevice() == InputDevice::Gamepad);
    }

    TEST_CASE("A key goes on when the gamepad is lost, and the game hears it wasn't in use") {
        Player player;
        player.World->Add({ "Jump", { KeyCode::E, GamepadCode::South } });
        Actions::Pop(player.World);
        Actions::Push(player.World);
        player.Update();

        bool wasInUse = true;
        Listener onLoss = Events::Listen<DeviceLost>([&](const DeviceLost& loss) { wasInUse = loss.WasInUse; });

        player.Send<GamepadInputEvent>(0, GamepadCode::South, Vec2f(1.0f, 0.0f));
        player.Press(KeyCode::E);
        player.Update();

        player.Send<GamepadLostEvent>(0);
        CHECK(player.Update().empty());
        CHECK(Actions::IsHeld("Jump"));
        CHECK_FALSE(wasInUse);
    }

    TEST_CASE("The project's sets are on, and names in the others are known") {
        TempFolder folder;
        AssetTypes::RegisterEngineTypes();
        AssetManager::Open(folder.Path(), "raw");

        Player player;
        Actions::Reset();

        Ref<ActionSet> boat = CreateRef<ActionSet>();
        boat->SetCodeName("Boat");
        boat->Add({ "Anchor", { KeyCode::Q } });
        REQUIRE(AssetManager::Save(player.World, "input/World.thebble"));
        REQUIRE(AssetManager::Save(boat, "input/Boat.thebble"));

        ErrorLog log;
        Actions::Use({ player.World->GetID(), Thane::GUID::Generate() });
        CHECK(log.Errors.size() == 1);

        Actions::IsHeld("Anchor");
        player.Press(KeyCode::Space);
        CHECK(player.Update() == Moments { "Attack started", "Attack triggered" });
        CHECK(log.Errors.size() == 1);

        AssetManager::Open(folder / "missing", "raw");
    }

    TEST_CASE("A wrong input in one of the project's sets is reported once") {
        TempFolder folder;
        AssetTypes::RegisterEngineTypes();
        REQUIRE(SaveFile(folder / "assets/World.thebble", std::string("Thebble: 1\nType: ActionSet\nTypeVersion: 1\nId: ") + s_WorldID +
                                                              "\nCodeName: World\nData:\n  Actions:\n    - {Name: Attack, Inputs: [Key.Spcae]}\n"));
        AssetManager::Open(folder.Path(), "raw");
        Actions::Reset();

        ErrorLog log;
        Actions::Use({ Thane::GUID::FromString(s_WorldID) });
        CHECK(log.Errors.size() == 1);

        Actions::Reset();
        AssetManager::Open(folder / "missing", "raw");
    }
}
