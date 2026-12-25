#include <doctest/doctest.h>

#include <Core/PlatformInfo.h>

#ifdef THN_PLATFORM_MACOS

#include <algorithm>
#include <vector>

#include <CoreFoundation/CoreFoundation.h>
#include <objc/message.h>

#include <Core/Ref.h>
#include <GameController/GameController.hpp>
#include <Platform/OS/MacOS/MacGamepads.h>

#include "sent_inputs.h"

using namespace Thane;

namespace {
    std::vector<GC::Controller*> s_PluggedIn;

    id GetPluggedIn(id, SEL) {
        return (id)NS::Array::array((const NS::Object* const*)s_PluggedIn.data(), s_PluggedIn.size());
    }

    GC::ButtonInput* s_Touchpad = nullptr;

    NS::Dictionary* GetButtonsWithTouchpad(id, SEL) {
        return NS::Dictionary::dictionary(s_Touchpad, GCInputDualShockTouchpadButton);
    }

    const char* s_ProductName = "";

    NS::String* GetProductName(id, SEL) {
        return NS::String::string(s_ProductName, NS::UTF8StringEncoding);
    }

    GC::Controller* MakeController(const char* kind) {
        auto make = (GC::Controller* (*)(Class, SEL))objc_msgSend;
        return make(objc_getClass("GCController"), sel_registerName(kind));
    }

    GC::Controller* MakeGamepad() {
        return MakeController("controllerWithExtendedGamepad");
    }

    GC::Controller* MakeSmallRemote() {
        return MakeController("controllerWithMicroGamepad");
    }

    bool IsHeardInBackground() {
        return ((bool (*)(Class, SEL))objc_msgSend)(objc_getClass("GCController"), sel_registerName("shouldMonitorBackgroundEvents"));
    }

    void SetButton(GC::ButtonInput* button, float amount) {
        ((void (*)(void*, SEL, float))objc_msgSend)(button, sel_registerName("setValue:"), amount);
    }

    void SetDirection(GC::DirectionPad* pad, float x, float y) {
        ((void (*)(void*, SEL, float, float))objc_msgSend)(pad, sel_registerName("setValueForXAxis:yAxis:"), x, y);
    }

    bool HasHandler(const void* input) {
        return ((id (*)(const void*, SEL))objc_msgSend)(input, sel_registerName("valueChangedHandler"));
    }

    class SwappedMethod {
    public:
        SwappedMethod(Method method, IMP replacement) : m_Method(method), m_Original(method_setImplementation(method, replacement)) {}
        ~SwappedMethod() { method_setImplementation(m_Method, m_Original); }

    private:
        Method m_Method;
        IMP m_Original;
    };

    class FakeGamepads {
    public:
        ~FakeGamepads() {
            Close();
            s_PluggedIn.clear();
            m_Pool->release();
        }

        SentInputs Update() {
            CFRunLoopRunInMode(kCFRunLoopDefaultMode, 0.01, false);
            return SendWithoutEventLoop();
        }

        SentInputs SendWithoutEventLoop() {
            SentInputs sent;
            m_Gamepads->SendInputs(CollectInto(sent, Lost, Found));
            return sent;
        }

        void Close() { m_Gamepads = nullptr; }

        std::vector<int> Lost;
        FoundGamepads Found;

    private:
        NS::AutoreleasePool* m_Pool = NS::AutoreleasePool::alloc()->init();
        SwappedMethod m_Controllers = { class_getClassMethod(objc_getClass("GCController"), sel_registerName("controllers")), (IMP)GetPluggedIn };
        Scope<MacGamepads> m_Gamepads = CreateScope<MacGamepads>();
    };

    const Vec2f Rest = { 0.0f, 0.0f };
    const Vec2f Pressed = { 1.0f, 0.0f };
}

TEST_SUITE("MacGamepads") {
    TEST_CASE("Every button and stick of Apple's gamepad has its place") {
        FakeGamepads fakes;
        GC::Controller* controller = MakeGamepad();
        GC::ExtendedGamepad* gamepad = controller->extendedGamepad();
        s_PluggedIn = { controller };
        CHECK(fakes.Update().empty());

        const std::pair<GC::ButtonInput*, GamepadCode> buttons[] = {
            { gamepad->buttonA(), GamepadCode::South }, { gamepad->buttonB(), GamepadCode::East }, { gamepad->buttonX(), GamepadCode::West }, { gamepad->buttonY(), GamepadCode::North },
            { gamepad->buttonMenu(), GamepadCode::Start }, { gamepad->buttonOptions(), GamepadCode::Select },
            { gamepad->leftShoulder(), GamepadCode::LeftShoulder }, { gamepad->rightShoulder(), GamepadCode::RightShoulder },
            { gamepad->leftTrigger(), GamepadCode::LeftTrigger }, { gamepad->rightTrigger(), GamepadCode::RightTrigger },
            { gamepad->leftThumbstickButton(), GamepadCode::LeftStickPress }, { gamepad->rightThumbstickButton(), GamepadCode::RightStickPress }
        };
        for (const auto& [button, input] : buttons) {
            SetButton(button, 0.75f);
            CHECK(fakes.Update() == SentInputs { { 0, input, { 0.75f, 0.0f } } });
            SetButton(button, 0.0f);
            CHECK(fakes.Update() == SentInputs { { 0, input, Rest } });
        }

        const std::pair<GC::DirectionPad*, GamepadCode> pads[] = {
            { gamepad->dpad(), GamepadCode::DPad }, { gamepad->leftThumbstick(), GamepadCode::LeftStick }, { gamepad->rightThumbstick(), GamepadCode::RightStick }
        };
        for (const auto& [pad, input] : pads) {
            SetDirection(pad, -1.0f, 0.0f);
            CHECK(fakes.Update() == SentInputs { { 0, input, { -1.0f, 0.0f } } });
            SetDirection(pad, 0.0f, 1.0f);
            CHECK(fakes.Update() == SentInputs { { 0, input, { 0.0f, 1.0f } } });
            SetDirection(pad, 0.0f, 0.0f);
            CHECK(fakes.Update() == SentInputs { { 0, input, Rest } });
        }
    }

    TEST_CASE("The press of a touchpad is heard, on a gamepad that has one") {
        SwappedMethod buttons(class_getInstanceMethod(objc_getClass("GCExtendedGamepad"), sel_registerName("buttons")), (IMP)GetButtonsWithTouchpad);
        FakeGamepads fakes;
        GC::Controller* controller = MakeGamepad();
        s_Touchpad = MakeGamepad()->extendedGamepad()->buttonA();
        s_PluggedIn = { controller };
        fakes.Update();

        SetButton(s_Touchpad, 1.0f);
        SetButton(s_Touchpad, 0.0f);
        CHECK(fakes.Update() == SentInputs { { 0, GamepadCode::TouchpadPress, Pressed }, { 0, GamepadCode::TouchpadPress, Rest } });

        fakes.Close();
        CHECK(!HasHandler(s_Touchpad));
    }

    TEST_CASE("Taps between two frames are heard, in their order") {
        FakeGamepads fakes;
        GC::Controller* controller = MakeGamepad();
        GC::ExtendedGamepad* gamepad = controller->extendedGamepad();
        s_PluggedIn = { controller };
        fakes.Update();

        SetButton(gamepad->buttonB(), 1.0f);
        SetButton(gamepad->buttonA(), 1.0f);
        SetButton(gamepad->buttonB(), 0.0f);
        SetButton(gamepad->buttonA(), 0.0f);
        CHECK(fakes.Update() == SentInputs { { 0, GamepadCode::East, Pressed }, { 0, GamepadCode::South, Pressed }, { 0, GamepadCode::East, Rest }, { 0, GamepadCode::South, Rest } });

        const Vec2f taps[] = { { 1.0f, 0.0f }, { 0.0f, 1.0f }, { 1.0f, 1.0f } };
        for (Vec2f tap : taps) {
            SetDirection(gamepad->dpad(), tap.X, tap.Y);
            SetDirection(gamepad->dpad(), 0.0f, 0.0f);
            CHECK(fakes.Update() == SentInputs { { 0, GamepadCode::DPad, tap }, { 0, GamepadCode::DPad, Rest } });
        }
    }

    TEST_CASE("The d-pad passes through no direction that wasn't pressed") {
        FakeGamepads fakes;
        GC::Controller* controller = MakeGamepad();
        GC::DirectionPad* pad = controller->extendedGamepad()->dpad();
        s_PluggedIn = { controller };
        fakes.Update();

        const Vec2f directions[] = { { 1.0f, 1.0f }, { -1.0f, 0.0f }, { 0.0f, 1.0f }, { 1.0f, -1.0f }, { 0.0f, 0.0f } };
        for (Vec2f direction : directions) {
            SetDirection(pad, direction.X, direction.Y);
            CHECK(fakes.Update() == SentInputs { { 0, GamepadCode::DPad, direction } });
        }
    }

    TEST_CASE("Sticks are sent before the buttons of the same frame") {
        FakeGamepads fakes;
        GC::Controller* controller = MakeGamepad();
        s_PluggedIn = { controller };
        fakes.Update();

        SetButton(controller->extendedGamepad()->rightTrigger(), 1.0f);
        SetDirection(controller->extendedGamepad()->leftThumbstick(), 1.0f, 0.0f);
        CHECK(fakes.Update() == SentInputs { { 0, GamepadCode::LeftStick, { 1.0f, 0.0f } }, { 0, GamepadCode::RightTrigger, Pressed } });
    }

    TEST_CASE("A button is only sent once Apple tells of it") {
        FakeGamepads fakes;
        GC::Controller* controller = MakeGamepad();
        s_PluggedIn = { controller };
        fakes.Update();

        SetButton(controller->extendedGamepad()->leftTrigger(), 0.6f);
        CHECK(fakes.SendWithoutEventLoop().empty());
        CHECK(fakes.Update() == SentInputs { { 0, GamepadCode::LeftTrigger, { 0.6f, 0.0f } } });
    }

    TEST_CASE("What is held while plugging in is heard") {
        FakeGamepads fakes;
        GC::Controller* controller = MakeGamepad();
        SetButton(controller->extendedGamepad()->buttonA(), 1.0f);
        SetDirection(controller->extendedGamepad()->dpad(), 0.0f, 1.0f);

        s_PluggedIn = { controller };
        SentInputs sent = fakes.Update();
        CHECK(sent.size() == 2);
        CHECK(std::count(sent.begin(), sent.end(), SentInput { 0, GamepadCode::South, Pressed }) == 1);
        CHECK(std::count(sent.begin(), sent.end(), SentInput { 0, GamepadCode::DPad, { 0.0f, 1.0f } }) == 1);
    }

    TEST_CASE("A gamepad that is pulled out in the middle of a press is no longer heard") {
        FakeGamepads fakes;
        GC::Controller* controller = MakeGamepad();
        GC::ExtendedGamepad* gamepad = controller->extendedGamepad();
        s_PluggedIn = { controller };
        fakes.Update();
        CHECK(HasHandler(gamepad->buttonA()));
        CHECK(HasHandler(gamepad->dpad()));

        SetButton(gamepad->buttonA(), 1.0f);
        s_PluggedIn.clear();
        CHECK(fakes.Update().empty());
        CHECK(!HasHandler(gamepad->buttonA()));
        CHECK(!HasHandler(gamepad->dpad()));
    }

    TEST_CASE("Nothing listens to a gamepad after the window is gone") {
        FakeGamepads fakes;
        GC::Controller* controller = MakeGamepad();
        s_PluggedIn = { controller };
        fakes.Update();

        fakes.Close();
        CHECK(!HasHandler(controller->extendedGamepad()->buttonA()));
        CHECK(!HasHandler(controller->extendedGamepad()->dpad()));
    }

    TEST_CASE("A gamepad keeps its number, and the next one takes the first that is free") {
        FakeGamepads fakes;
        GC::Controller* first = MakeGamepad();
        GC::Controller* second = MakeGamepad();
        s_PluggedIn = { first, second };
        fakes.Update();

        SetButton(first->extendedGamepad()->buttonA(), 1.0f);
        CHECK(fakes.Update() == SentInputs { { 0, GamepadCode::South, Pressed } });

        s_PluggedIn = { second };
        CHECK(fakes.Update() == SentInputs { { 0, GamepadCode::South, Rest } });
        CHECK(fakes.Lost == std::vector<int> { 0 });

        SetButton(second->extendedGamepad()->buttonB(), 1.0f);
        CHECK(fakes.Update() == SentInputs { { 1, GamepadCode::East, Pressed } });

        GC::Controller* third = MakeGamepad();
        SetButton(third->extendedGamepad()->buttonX(), 1.0f);
        s_PluggedIn = { second, third };
        CHECK(fakes.Update() == SentInputs { { 0, GamepadCode::West, Pressed } });
    }

    TEST_CASE("The kind of a gamepad comes from the name Apple gives it") {
        const std::pair<const char*, GamepadKind> names[] = {
            { "DualSense", GamepadKind::PlayStation }, { "DualShock 4", GamepadKind::PlayStation },
            { "Switch Pro Controller", GamepadKind::Switch }, { "Nintendo Switch Joy-Con (L/R)", GamepadKind::Switch },
            { "Xbox One", GamepadKind::Xbox }, { "HID", GamepadKind::Xbox }
        };

        for (const auto& [name, kind] : names) {
            FakeGamepads fakes;
            GC::Controller* controller = MakeGamepad();
            SwappedMethod productName(class_getInstanceMethod(object_getClass((id)controller), sel_registerName("productCategory")), (IMP)GetProductName);
            s_ProductName = name;
            s_PluggedIn = { controller };

            fakes.Update();
            fakes.Update();
            CHECK(fakes.Found == FoundGamepads { { 0, kind } });
        }
    }

    TEST_CASE("A gamepad swapped for another between two updates leaves its number to it") {
        FakeGamepads fakes;
        GC::Controller* first = MakeGamepad();
        GC::Controller* second = MakeGamepad();
        s_PluggedIn = { first };
        fakes.Update();

        SetButton(second->extendedGamepad()->buttonA(), 1.0f);
        s_PluggedIn = { second };
        CHECK(fakes.Update() == SentInputs { { 0, GamepadCode::South, Pressed } });
    }

    TEST_CASE("A small remote takes no number") {
        FakeGamepads fakes;
        GC::Controller* gamepad = MakeGamepad();
        SetButton(gamepad->extendedGamepad()->buttonA(), 1.0f);

        s_PluggedIn = { MakeSmallRemote(), gamepad };
        CHECK(fakes.Update() == SentInputs { { 0, GamepadCode::South, Pressed } });
    }

    TEST_CASE("Gamepads are heard while another app is in front") {
        GC::Controller::setShouldMonitorBackgroundEvents(false);
        FakeGamepads fakes;
        CHECK(IsHeardInBackground());
    }
}

#endif
