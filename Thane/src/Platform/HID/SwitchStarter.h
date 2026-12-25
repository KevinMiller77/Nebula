#pragma once

#include <functional>
#include <future>
#include <optional>
#include <unordered_map>

#include "HidGamepads.h"

namespace Thane {
    class SwitchStarter {
    public:
        using StartFn = std::function<std::optional<StickRanges>()>;

        void Begin(const void* handle, const HidProduct& product, const StartFn& start);
        void Cancel(const void* handle);
        bool IsStarting(const void* handle) const;

        void AddStarted(HidGamepads& gamepads, float passedSeconds);

    private:
        struct Attempt {
            HidProduct Product;
            StartFn Start;

            std::future<std::optional<StickRanges>> Answer;
            float SecondsToNextTry = 0.0f;
        };

        std::unordered_map<const void*, Attempt> m_Attempts;
    };
}
