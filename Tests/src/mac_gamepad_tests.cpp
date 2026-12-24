#include <doctest/doctest.h>

#include <Core/PlatformInfo.h>

#ifdef THN_PLATFORM_MACOS

#include <vector>

#include <objc/message.h>

#include <GameController/GameController.hpp>
#include <Platform/OS/MacOS/MacGamepads.h>

#include "sent_inputs.h"

using namespace Thane;

namespace {
    std::vector<GC::Controller*> s_PluggedIn;

    id GetPluggedIn(id, SEL) {
        return (id)NS::Array::array((const NS::Object* const*)s_PluggedIn.data(), s_PluggedIn.size());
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

    class FakeGamepads {
    public:
        FakeGamepads() {
            m_Controllers = class_getClassMethod(objc_getClass("GCController"), sel_registerName("controllers"));
            m_Original = method_setImplementation(m_Controllers, (IMP)GetPluggedIn);
        }

        ~FakeGamepads() {
            method_setImplementation(m_Controllers, m_Original);
            s_PluggedIn.clear();
            m_Pool->release();
        }

        SentInputs Update() {
            SentInputs sent;
            m_Gamepads.SendInputs(CollectInto(sent));
            return sent;
        }

    private:
        NS::AutoreleasePool* m_Pool = NS::AutoreleasePool::alloc()->init();
        Method m_Controllers;
        IMP m_Original;
        MacGamepads m_Gamepads;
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

        SetButton(second->extendedGamepad()->buttonB(), 1.0f);
        CHECK(fakes.Update() == SentInputs { { 1, GamepadCode::East, Pressed } });

        GC::Controller* third = MakeGamepad();
        SetButton(third->extendedGamepad()->buttonX(), 1.0f);
        s_PluggedIn = { second, third };
        CHECK(fakes.Update() == SentInputs { { 0, GamepadCode::West, Pressed } });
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
