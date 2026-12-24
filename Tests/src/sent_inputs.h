#pragma once

#include <vector>

#include <Events/GamepadEvent.h>
#include <Events/GamepadTracker.h>

struct SentInput {
    int Gamepad;
    Thane::GamepadCode Input;
    Thane::Vec2f Amount;

    bool operator==(const SentInput& other) const { return Gamepad == other.Gamepad && Input == other.Input && Amount == other.Amount; }
};

using SentInputs = std::vector<SentInput>;

inline Thane::GamepadTracker::EventCallbackFn CollectInto(SentInputs& sent) {
    return [&sent](Thane::Event& event) {
        auto& input = static_cast<Thane::GamepadInputEvent&>(event);
        sent.push_back({ input.GetGamepad(), input.GetInput(), input.GetValue() });
    };
}
