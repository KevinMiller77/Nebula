#include "AppStates.h"

#include <deque>
#include <functional>
#include <utility>

#include <Actions/Actions.h>
#include <Graphics/Renderer2D.h>
#include <Scene/Scenes.h>
#include <Utils/Logging.h>
#include <Utils/UsedNames.h>

namespace Thane {
    Str( AppState );

    static constexpr int s_MaxChangesInFrame = 32;

    struct AppStatesState {
        std::vector<Ref<AppState>> FromBottom;
        std::deque<std::function<void()>> Changes;
    };

    static AppStatesState s_AppStates;

    static size_t FindState(const AppState* state) {
        const std::vector<Ref<AppState>>& states = s_AppStates.FromBottom;
        return std::find_if(states.begin(), states.end(), [&](const Ref<AppState>& other) { return other.get() == state; }) - states.begin();
    }

    static bool IsStateOn(const AppState* state) {
        return FindState(state) < s_AppStates.FromBottom.size();
    }

    static void MakeStateNameUnique(AppState& state) {
        UsedNames used;
        for (const Ref<AppState>& other : s_AppStates.FromBottom)
            used.Add(other->GetName());

        state.SetName(used.FindFree(state.GetName(), Str::AppState));
    }

    static void AddState(const Ref<AppState>& state) {
        if (IsStateOn(state.get())) {
            LOG_INF("[App] The state %s is already on, so it isn't pushed again\n", state->GetName().c_str());
            return;
        }

        MakeStateNameUnique(*state);
        s_AppStates.FromBottom.push_back(state);
        Actions::AddGroup(state.get(), state->Blocks, state->ActionSets);
        state->OnAttach();
    }

    static void RemoveState(const AppState* state, const std::string& name) {
        size_t index = FindState(state);
        if (index == s_AppStates.FromBottom.size()) {
            LOG_WRN("[App] The state %s isn't on, so it can't be popped\n", name.c_str());
            return;
        }

        Ref<AppState> removed = s_AppStates.FromBottom[index];
        removed->OnDetach();
        Actions::RemoveGroup(state);
        s_AppStates.FromBottom.erase(s_AppStates.FromBottom.begin() + index);
    }

    static void ReplaceState(const Ref<AppState>& from, const Ref<AppState>& to) {
        size_t index = FindState(from.get());
        if (index == s_AppStates.FromBottom.size() || IsStateOn(to.get())) {
            LOG_WRN("[App] Can't swap the state %s for %s, because the first has to be on and the second off\n", from->GetName().c_str(), to->GetName().c_str());
            return;
        }

        from->OnDetach();
        MakeStateNameUnique(*to);
        s_AppStates.FromBottom[index] = to;
        Actions::ReplaceGroup(from.get(), to.get(), to->Blocks, to->ActionSets);
        to->OnAttach();
    }

    static void RemoveAllStates() {
        while (!s_AppStates.FromBottom.empty()) {
            const AppState* top = s_AppStates.FromBottom.back().get();
            RemoveState(top, top->GetName());
        }
    }

    static void AddChange(bool hasStates, const std::function<void()>& change) {
        if (hasStates)
            s_AppStates.Changes.push_back(change);
        else
            LOG_ERR("[App] Can't turn a state on or off that is null\n");
    }

    void AppStates::Push(const Ref<AppState>& state) {
        AddChange(state != nullptr, [=] { AddState(state); });
    }

    void AppStates::Pop(const Ref<AppState>& state) {
        Pop(state.get());
    }

    void AppStates::Pop(const AppState* state) {
        std::string name = state ? state->GetName() : "";
        AddChange(state != nullptr, [=] { RemoveState(state, name); });
    }

    void AppStates::Swap(const Ref<AppState>& from, const Ref<AppState>& to) {
        AddChange(from && to, [=] { ReplaceState(from, to); });
    }

    void AppStates::Use(const std::vector<Ref<AppState>>& states) {
        bool hasStates = std::find(states.begin(), states.end(), nullptr) == states.end();
        AddChange(hasStates, [=] {
            RemoveAllStates();
            std::for_each(states.begin(), states.end(), AddState);
        });
    }

    const std::vector<Ref<AppState>>& AppStates::GetFromBottom() {
        return s_AppStates.FromBottom;
    }

    static bool HasStateThat(bool AppState::* stopsBelow) {
        const std::vector<Ref<AppState>>& states = s_AppStates.FromBottom;
        return std::any_of(states.begin(), states.end(), [&](const Ref<AppState>& state) { return (*state).*stopsBelow; });
    }

    bool AppStates::HidesScene() { return HasStateThat(&AppState::HidesBelow); }

    // The highest state that pauses or hides, and those above it
    static std::vector<Ref<AppState>> GetStatesFrom(bool AppState::* stopsBelow) {
        const std::vector<Ref<AppState>>& states = s_AppStates.FromBottom;
        auto highest = std::find_if(states.rbegin(), states.rend(), [&](const Ref<AppState>& state) { return (*state).*stopsBelow; });

        return { highest != states.rend() ? highest.base() - 1 : states.begin(), states.end() };
    }

    void AppStates::OnFixedUpdate(float dt) {
        for (const Ref<AppState>& state : GetStatesFrom(&AppState::PausesBelow))
            state->OnFixedUpdate(dt);
    }

    void AppStates::OnUpdate(float ts) {
        for (const Ref<AppState>& state : GetStatesFrom(&AppState::PausesBelow))
            state->OnUpdate(ts);
    }

    void AppStates::OnEvent(Event& event) {
        const std::vector<Ref<AppState>>& states = s_AppStates.FromBottom;
        for (auto state = states.rbegin(); state != states.rend() && !event.IsHandled(); ++state)
            (*state)->OnPlatformEvent(event);
    }

    void AppStates::OnImGuiRender() {
        for (const Ref<AppState>& state : s_AppStates.FromBottom)
            state->OnImGuiRender();
    }

    void AppStates::Draw() {
        for (const Ref<AppState>& state : GetStatesFrom(&AppState::HidesBelow))
            Renderer2D::DrawOnScreen([&](const Vec2f& screenSize) { state->OnDraw(screenSize); });
    }

    void AppStates::ApplyChanges() {
        for (int count = 0; !s_AppStates.Changes.empty(); count++) {
            if (count == s_MaxChangesInFrame) {
                LOG_ERR("[App] The states changed %d times in one frame, so the rest is dropped. Does a state push another one each time?\n", count);
                s_AppStates.Changes.clear();
                break;
            }

            std::function<void()> change = std::move(s_AppStates.Changes.front());
            s_AppStates.Changes.pop_front();
            change();
        }

        Scenes::SetPaused(HasStateThat(&AppState::PausesBelow));
    }

    void AppStates::Shutdown() {
        RemoveAllStates();
        s_AppStates = {};
    }

    void AppState::Close() { AppStates::Pop(this); }
}
