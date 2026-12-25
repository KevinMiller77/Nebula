#include <doctest/doctest.h>

#include <Actions/Actions.h>
#include <Asset/AssetFile.h>
#include <Asset/AssetManager.h>
#include <Asset/AssetTypes.h>
#include <Core/InputSettings.h>
#include <Events/Events.h>
#include <Events/GamepadEvent.h>
#include <Events/KeyEvent.h>
#include <Graphics/TextLayout.h>
#include <Prompts/InputPrompts.h>
#include <Utils/FileIO.h>

#include "error_log.h"
#include "temp_folder.h"
#include "test_keys.h"

using namespace Thane;

namespace {
    using Inputs = std::vector<InputCode>;
    using Sets = std::vector<Ref<PromptSet>>;

    struct OwnPictures {
        TempFolder Folder;
        Ref<TextureAsset> Sheet = CreateRef<TextureAsset>();
        Ref<PromptSet> Own;

        OwnPictures() {
            AssetTypes::RegisterEngineTypes();
            REQUIRE(SaveFile(Folder / "keys.ppm", "P6 2 2 255\n" + std::string(2 * 2 * 3, '\x7f')));
            REQUIRE(Sheet->Import(Folder / "keys.ppm"));

            Reopen();
            REQUIRE(AssetManager::Save(Sheet, "Sheet.thebble"));
            Own = PromptSet::Create(Sheet, 2);
            Own->SetCell(KeyCode::F13, { 0, 0 });
            REQUIRE(AssetManager::Save(Own, "Own.thebble"));
        }

        ~OwnPictures() {
            InputSettings::Use({});
            AssetManager::Open(Folder / "missing", "raw");
        }

        std::filesystem::path File() const { return Folder / "assets/Own.thebble"; }

        void Reopen() { REQUIRE(AssetManager::Open(Folder.Path(), "raw")); }

        void UseForKeyboard() {
            InputSettings settings;
            settings.KeyboardPrompts = Own->GetID();
            REQUIRE(InputSettings::Use(settings));
        }
    };

    struct ActiveSets {
        Ref<ActionSet> World = CreateRef<ActionSet>();
        Ref<ActionSet> Boat = CreateRef<ActionSet>();

        ActiveSets() {
            Actions::Reset();

            World->Add({ "Move", ActionKind::Axis2D, { GamepadCode::LeftStick, TestKeys::WASD } });
            World->Add({ "Attack", { GamepadCode::West, MouseCode::ButtonLeft, KeyCode::Space } });
            World->Add({ "Honk", { GamepadCode::East } });
            World->Add({ "Dance" });
            Boat->Add({ "Attack", { KeyCode::F } });
            Boat->Add({ "Steer", ActionKind::Axis, { ActionInput::Axis(KeyCode::Q, KeyCode::E) } });

            Actions::Push(World);
            Actions::Update(0.0f);
        }

        ~ActiveSets() { Actions::Reset(); }
    };
}

TEST_SUITE("InputPrompts") {
    TEST_CASE("The text of an input is what a player calls it") {
        CHECK(InputPrompts::GetText(KeyCode::E) == "E");
        CHECK(InputPrompts::GetText(KeyCode::D1) == "1");
        CHECK(InputPrompts::GetText(KeyCode::D) == "D");
        CHECK(InputPrompts::GetText(KeyCode::F13) == "F13");
        CHECK(InputPrompts::GetText(KeyCode::KP7) == "Num 7");
        CHECK(InputPrompts::GetText(KeyCode::KPSubtract) == "Num -");
        CHECK(InputPrompts::GetText(KeyCode::KPEnter) == "Num Enter");
        CHECK(InputPrompts::GetText(KeyCode::LeftShift) == "Left Shift");

        CHECK(InputPrompts::GetText(MouseCode::ButtonLeft) == "Mouse Left");
        CHECK(InputPrompts::GetText(MouseCode::WheelUp) == "Mouse Wheel Up");
        CHECK(InputPrompts::GetText(GamepadCode::DPadUp) == "DPad Up");

        CHECK(InputPrompts::GetText(InputCode::FromName("Key.Spcae")) == "Key.Spcae");
    }

    TEST_CASE("The kind of gamepad decides the pictures and the texts") {
        AssetTypes::RegisterEngineTypes();
        Sets keyboard = InputPrompts::GetPromptSets(InputCode::DeviceKind::Keyboard);
        Sets xbox = InputPrompts::GetPromptSets(InputCode::DeviceKind::Gamepad);
        REQUIRE(keyboard.size() == 1);
        REQUIRE(xbox.size() == 1);
        CHECK(InputPrompts::GetPromptSets(InputCode::DeviceKind::Mouse) == keyboard);
        CHECK(InputPrompts::GetText(GamepadCode::South) == "A");
        CHECK(InputPrompts::GetText(GamepadCode::LeftStickPress) == "LS");

        InputPrompts::SetGamepadKind(GamepadKind::Switch);
        CHECK(InputPrompts::GetPromptSets(InputCode::DeviceKind::Gamepad) != xbox);
        CHECK(InputPrompts::GetPromptSets(InputCode::DeviceKind::Keyboard) == keyboard);
        CHECK(InputPrompts::GetText(GamepadCode::South) == "B");

        InputPrompts::SetGamepadKind(GamepadKind::PlayStation);
        CHECK(InputPrompts::GetText(GamepadCode::South) == "Cross");
        CHECK(InputPrompts::GetText(GamepadCode::TouchpadPress) == "Touchpad");
        CHECK(InputPrompts::GetPictureSize(GamepadCode::TouchpadPress));
        InputPrompts::SetGamepadKind(std::nullopt);
    }

    TEST_CASE("A game's own pictures come first, and the engine's fill the gaps") {
        AssetTypes::RegisterEngineTypes();
        Sets engine = InputPrompts::GetPromptSets(InputCode::DeviceKind::Gamepad);

        OwnPictures game;
        InputSettings settings;
        settings.GamepadPrompts[GamepadKind::Xbox] = game.Own->GetID();
        REQUIRE(InputSettings::Use(settings));

        Sets sets = InputPrompts::GetPromptSets(InputCode::DeviceKind::Gamepad);
        REQUIRE(sets.size() == 2);
        CHECK(sets[0]->GetID() == game.Own->GetID());
        CHECK(sets[1] == engine.at(0));
        CHECK(InputPrompts::GetPictureSize(GamepadCode::South));
        CHECK(InputPrompts::GetPromptSets(InputCode::DeviceKind::Keyboard).size() == 1);

        InputPrompts::SetGamepadKind(GamepadKind::Switch);
        CHECK(InputPrompts::GetPromptSets(InputCode::DeviceKind::Gamepad).size() == 1);
        InputPrompts::SetGamepadKind(std::nullopt);

        InputSettings::Use({});
        CHECK(InputPrompts::GetPromptSets(InputCode::DeviceKind::Gamepad) == engine);
    }

    TEST_CASE("A game can add a picture the engine doesn't have, for keys and for the mouse") {
        OwnPictures game;
        CHECK_FALSE(InputPrompts::GetPictureSize(KeyCode::F13));

        game.UseForKeyboard();
        CHECK(InputPrompts::GetPictureSize(KeyCode::F13));
        CHECK(InputPrompts::GetPromptSets(InputCode::DeviceKind::Mouse).size() == 2);
    }

    TEST_CASE("A text leaves room for a wide key, also when it wraps or is centered") {
        OwnPictures game;
        game.Own = PromptSet::Create(game.Sheet, 1);
        game.Own->SetCell(KeyCode::F13, { 0, 0, 2 });
        game.Own->SetCell(KeyCode::F14, { 0, 1 });
        REQUIRE(AssetFile::Save(*game.Own, game.File()));
        game.Reopen();
        game.UseForKeyboard();

        TextParams params;
        params.RichText = true;
        params.Align = TextAlign::Center;
        params.MaxWidth = 3.5f;

        std::vector<PlacedPrompt> prompts = LayoutText("{Key.F13}{Key.F14} {Key.F13}", Font(), params).Prompts;
        REQUIRE(prompts.size() == 3);
        CHECK(prompts[0].Size == Vec2f(2.0f, 1.0f));
        CHECK(prompts[0].Center.X == doctest::Approx(1.25f));
        CHECK(prompts[1].Center.X == doctest::Approx(2.75f));
        CHECK(prompts[2].Center.X == doctest::Approx(1.75f));
        CHECK(prompts[2].Center.Y < prompts[0].Center.Y);
    }

    TEST_CASE("Pictures are found once they are saved, and read again when the project is opened again") {
        OwnPictures game;
        std::filesystem::rename(game.File(), game.Folder / "away.thebble");
        game.Reopen();
        game.UseForKeyboard();
        CHECK_FALSE(InputPrompts::GetPictureSize(KeyCode::F13));

        std::filesystem::rename(game.Folder / "away.thebble", game.File());
        game.Reopen();
        CHECK(InputPrompts::GetPictureSize(KeyCode::F13));
        CHECK_FALSE(InputPrompts::GetPictureSize(KeyCode::F14));

        game.Own->SetCell(KeyCode::F14, { 0, 0 });
        REQUIRE(AssetFile::Save(*game.Own, game.File()));
        game.Reopen();
        CHECK(InputPrompts::GetPictureSize(KeyCode::F14));
    }

    TEST_CASE("Pictures that can't be read are reported once, and the engine's are used") {
        OwnPictures game;
        game.Own = PromptSet::Create(nullptr, 0);
        REQUIRE(AssetFile::Save(*game.Own, game.File()));
        game.Reopen();
        game.UseForKeyboard();

        CHECK(InputPrompts::GetPictureSize(KeyCode::E));
        ErrorLog log;
        CHECK(InputPrompts::GetPictureSize(KeyCode::E));
        CHECK(log.Errors.empty());
    }

    TEST_CASE("Pictures that are missing are reported once, and the engine's are used") {
        AssetTypes::RegisterEngineTypes();
        InputSettings settings;
        settings.KeyboardPrompts = Thane::GUID::Generate();
        InputSettings::Use(settings);

        ErrorLog log;
        CHECK(InputPrompts::GetPictureSize(KeyCode::E));
        CHECK(InputPrompts::GetPictureSize(KeyCode::E));
        CHECK(log.Errors.size() == 1);
        InputSettings::Use({});
    }

    TEST_CASE("An action shows its first key or mouse input, or else its first one") {
        ActiveSets sets;
        CHECK(InputPrompts::GetInputs("Attack") == Inputs { MouseCode::ButtonLeft });
        CHECK(InputPrompts::GetInputs("Move") == Inputs { KeyCode::W, KeyCode::A, KeyCode::S, KeyCode::D });
        CHECK(InputPrompts::GetInputs("Honk") == Inputs { GamepadCode::East });

        CHECK(InputPrompts::GetText("Move") == "W A S D");
        CHECK(InputPrompts::GetText("Honk") == "B");
    }

    TEST_CASE("An action shows the input of the device in use") {
        ActiveSets sets;
        sets.World->Add({ "Map", { GamepadCode::TouchpadPress, GamepadCode::Select, KeyCode::M } });
        sets.World->Add({ "Sleep", { KeyCode::Z } });
        Actions::AddKnownNames(sets.World);
        Actions::Pop(sets.World);
        Actions::Push(sets.World);

        GamepadInputEvent push(0, GamepadCode::South, Vec2f(1.0f, 0.0f));
        Actions::OnEvent(push);
        Actions::Update(0.0f);
        CHECK(InputPrompts::GetText("Attack") == "X");
        CHECK(InputPrompts::GetInputs("Move") == Inputs { GamepadCode::LeftStick });
        CHECK(InputPrompts::GetText("Sleep") == "Z");

        CHECK(InputPrompts::GetText("Map") == "View");
        InputPrompts::SetGamepadKind(GamepadKind::PlayStation);
        CHECK(InputPrompts::GetText("Map") == "Touchpad");
        InputPrompts::SetGamepadKind(std::nullopt);

        KeyPressedEvent press((int)KeyCode::Z, 0);
        Actions::OnEvent(press);
        Actions::Update(0.0f);
        CHECK(InputPrompts::GetText("Attack") == "Mouse Left");
        CHECK(InputPrompts::GetText("Map") == "M");
    }

    TEST_CASE("The kind is the one of the gamepad used last, unless the game chose one") {
        ActiveSets sets;
        auto send = [](Event&& event) {
            Actions::OnEvent(event);
            Actions::Update(0.0f);
        };
        auto push = [&](int gamepad) {
            send(GamepadInputEvent(gamepad, GamepadCode::South, Vec2f(1.0f, 0.0f)));
            send(GamepadInputEvent(gamepad, GamepadCode::South, Vec2f(0.0f, 0.0f)));
            return InputPrompts::GetGamepadKind();
        };

        int changes = 0;
        Listener onChange = Events::Listen<DeviceChanged>([&](const DeviceChanged& change) {
            CHECK(change.Kind == Actions::GetGamepadKind());
            changes++;
        });

        send(GamepadFoundEvent(4, GamepadKind::PlayStation));
        send(GamepadFoundEvent(5, GamepadKind::Switch));
        CHECK(InputPrompts::GetText("Attack") == "Mouse Left");
        CHECK(InputPrompts::GetGamepadKind() == GamepadKind::PlayStation);
        CHECK(changes == 1);

        CHECK(push(5) == GamepadKind::Switch);
        CHECK(InputPrompts::GetText("Attack") == "Y");
        CHECK(push(4) == GamepadKind::PlayStation);
        CHECK(changes == 3);

        InputPrompts::SetGamepadKind(GamepadKind::Xbox);
        CHECK(push(5) == GamepadKind::Xbox);
        InputPrompts::SetGamepadKind(std::nullopt);
        CHECK(InputPrompts::GetGamepadKind() == GamepadKind::Switch);

        send(GamepadFoundEvent(6, GamepadKind::Xbox));
        send(GamepadLostEvent(6));
        CHECK(InputPrompts::GetGamepadKind() == GamepadKind::Switch);

        send(GamepadLostEvent(5));
        CHECK(InputPrompts::GetGamepadKind() == GamepadKind::PlayStation);
        CHECK(InputPrompts::GetText("Attack") == "Mouse Left");

        send(GamepadLostEvent(4));
        CHECK(InputPrompts::GetGamepadKind() == GamepadKind::PlayStation);

        changes = 0;
        send(GamepadFoundEvent(4, GamepadKind::Xbox));
        CHECK(InputPrompts::GetGamepadKind() == GamepadKind::Xbox);
        CHECK(changes == 1);
    }

    TEST_CASE("An input that can't work isn't shown") {
        ActiveSets sets;
        sets.Boat->Add({ "Jump", { InputCode::FromName("Key.Spcae"), KeyCode::Space } });
        sets.Boat->Add({ "Aim", ActionKind::Axis2D, { KeyCode::T, TestKeys::WASD } });

        Actions::AddKnownNames(sets.Boat);
        CHECK(InputPrompts::GetText("Jump") == "Space");
        CHECK(InputPrompts::GetText("Aim") == "W A S D");

        Actions::Push(sets.Boat);
        Actions::Update(0.0f);
        CHECK(InputPrompts::GetText("Jump") == "Space");
        CHECK(InputPrompts::GetText("Aim") == "W A S D");
    }

    TEST_CASE("The highest set that is on decides, and one that is off still answers") {
        ActiveSets sets;
        Actions::AddKnownNames(sets.Boat);
        CHECK(InputPrompts::GetText("Attack") == "Mouse Left");
        CHECK(InputPrompts::GetText("Steer") == "Q E");

        Actions::Push(sets.Boat);
        Actions::Update(0.0f);
        CHECK(InputPrompts::GetText("Attack") == "F");

        Ref<ActionSet> changed = CreateRef<ActionSet>();
        changed->Add({ "Steer", ActionKind::Axis, { ActionInput::Axis(KeyCode::Z, KeyCode::X) } });
        Actions::AddKnownNames(changed);
        Actions::Pop(sets.Boat);
        Actions::Update(0.0f);
        CHECK(InputPrompts::GetText("Steer") == "Z X");
    }

    TEST_CASE("A name is an input, an action, or a mistake that is reported once") {
        ActiveSets sets;
        ErrorLog log;
        CHECK(InputPrompts::FindInputs("Pad.South") == Inputs { GamepadCode::South });
        CHECK(InputPrompts::FindInputs("Attack") == Inputs { MouseCode::ButtonLeft });
        CHECK(InputPrompts::FindInputs("Dance") == Inputs {});
        CHECK(log.Errors.empty());

        CHECK_FALSE(InputPrompts::FindInputs("Attak"));
        CHECK_FALSE(InputPrompts::FindInputs("Attak"));
        CHECK_FALSE(InputPrompts::FindInputs("Kye.Q"));
        REQUIRE(log.Errors.size() == 2);
        CHECK(log.Errors[0].find("{Attack}") != std::string::npos);
        CHECK(log.Errors[1].find("{Key.Q}") != std::string::npos);
    }

    TEST_CASE("Without an input, the action's name is the text, and a wrong name is reported") {
        ActiveSets sets;
        ErrorLog log;

        CHECK(InputPrompts::GetPicture("Dance") == nullptr);
        CHECK(InputPrompts::GetText("Dance") == "Dance");
        Actions::Update(0.0f);
        CHECK(log.Errors.empty());

        CHECK(InputPrompts::GetText("Atack") == "Atack");
        Actions::Update(0.0f);
        REQUIRE(log.Errors.size() == 1);
        CHECK(log.Errors[0].find("Attack") != std::string::npos);
    }
}
