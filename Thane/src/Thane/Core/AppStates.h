#pragma once

#include <algorithm>
#include <memory>
#include <vector>

#include <Core/AppState.h>
#include <Core/Ref.h>
#include <Events/Event.h>

namespace Thane {
    class AppStates {
    public:
        static void Push(const Ref<AppState>& state);
        static void Pop(const Ref<AppState>& state);
        static void Swap(const Ref<AppState>& from, const Ref<AppState>& to);
        static void Use(const std::vector<Ref<AppState>>& states);

        template<typename T>
        static bool Has() {
            const std::vector<Ref<AppState>>& states = GetFromBottom();
            return std::any_of(states.begin(), states.end(), [](const Ref<AppState>& state) { return std::dynamic_pointer_cast<T>(state) != nullptr; });
        }

        static const std::vector<Ref<AppState>>& GetFromBottom();

        static bool HidesScene();

        static void OnFixedUpdate(float dt);
        static void OnUpdate(float ts);
        static void OnEvent(Event& event);
        static void OnImGuiRender();
        static void Draw();

        static void ApplyChanges();
        static void Shutdown();

    private:
        friend class AppState;

        static void Pop(const AppState* state);
    };
}
