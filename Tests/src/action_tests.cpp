#include <doctest/doctest.h>

#include <Actions/Actions.h>
#include <Asset/AssetManager.h>
#include <Asset/AssetTypes.h>
#include <Events/WindowEvent.h>
#include <Events/Events.h>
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
