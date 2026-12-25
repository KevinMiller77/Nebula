#include "Scenes.h"

#include <algorithm>
#include <optional>
#include <set>
#include <utility>

#include <Actions/Actions.h>
#include <Asset/AssetManager.h>
#include <Events/Events.h>
#include <Graphics/Renderer2D.h>
#include <Scene/Components.h>
#include <Scene/Scene.h>
#include <Scene/SceneAsset.h>
#include <Storage/Storage.h>
#include <Storage/StorageSnapshot.h>
#include <Storage/StoredScene.h>
#include <Utils/Logging.h>
#include <Utils/StringOps.h>

namespace Thane {
    LogStr( Closest,       ". The closest is " );
    LogStr( SameName,      " entry points called " );
    LogStr( NoneCalled,    "no entry point called " );
    LogStr( Defaults,      " default entry points" );
    LogStr( DefaultCounts, ", so the default one counts" );
    LogStr( NoDefault,     ", and no default one either" );
    LogStr( OneCounts,     ". Only one of them counts" );

    struct SceneSource {
        std::string Name;
        std::function<void(Scene&)> Build;
        Ref<SceneAsset> File;
    };

    struct WantedSwitch {
        std::string Name;
        SceneEntry Entry;
        Ref<SceneTransition> Transition;
        std::optional<StorageSnapshot> Snapshot;
    };

    enum class TransitionStep { None, Covering, Uncovering };

    struct RunningTransition {
        TransitionStep Step = TransitionStep::None;
        Ref<SceneTransition> Transition;
        float Covered = 0.0f;

        SceneSource NextScene;
        SceneEntry NextEntry;
        std::optional<StorageSnapshot> NextSnapshot;
    };

    struct ScenesState {
        std::vector<SceneFunction> Functions;
        GUID StartScene;

        Ref<Scene> Current;
        std::string CurrentName;
        SceneEntry Entry;
        std::set<std::string> EntryPointWarnings;

        Ref<SceneTransition> UsualTransition;
        std::optional<WantedSwitch> Wanted;
        RunningTransition Running;
        bool IsSwitching = false;
        bool IsPaused = false;
        bool PlacesArrivals = true;
    };

    static ScenesState s_Scenes;

    static const SceneFunction* FindSceneFunction(const std::string& name) {
        auto function = std::find_if(s_Scenes.Functions.begin(), s_Scenes.Functions.end(), [&](const SceneFunction& other) { return other.Name == name; });
        return function != s_Scenes.Functions.end() ? &*function : nullptr;
    }

    static std::vector<AssetEntry> GetSceneFiles() {
        std::vector<AssetEntry> files = AssetManager::GetAll();
        files.erase(std::remove_if(files.begin(), files.end(), [](const AssetEntry& entry) { return entry.Header.Type != SceneAsset::TypeName; }), files.end());

        return files;
    }

    static std::vector<std::string> GetSceneNames() {
        std::vector<std::string> names;
        for (const SceneFunction& function : s_Scenes.Functions)
            names.push_back(function.Name);

        for (const AssetEntry& file : GetSceneFiles())
            names.push_back(file.Header.CodeName);

        return names;
    }

    // The ID of a file, or the one that GetID makes from a name
    static std::string FindSceneName(const GUID& id) {
        for (const AssetEntry& file : GetSceneFiles()) {
            if (file.Header.ID == id)
                return file.Header.CodeName;
        }

        for (const std::string& name : GetSceneNames()) {
            if (Scenes::GetID(name) == id)
                return name;
        }

        return "";
    }

    bool Scenes::Exists(const std::string& name) {
        return FindSceneFunction(name) || AssetManager::Exists<SceneAsset>(name);
    }

    static std::optional<SceneSource> LoadSceneSource(const std::string& name) {
        if (const SceneFunction* function = FindSceneFunction(name))
            return SceneSource { name, function->Build, nullptr };

        for (const AssetEntry& file : GetSceneFiles()) {
            if (file.Header.CodeName != name)
                continue;

            if (Ref<SceneAsset> asset = std::dynamic_pointer_cast<SceneAsset>(AssetManager::Load(file)))
                return SceneSource { name, nullptr, asset };
        }

        LOG_ERR("[Scene] Couldn't load the scene %s\n", name.c_str());

        return std::nullopt;
    }

    bool Scenes::CanLoad(const std::string& name) {
        return LoadSceneSource(name).has_value();
    }

    // The next scenes begin paused too, and a transition can stop the one it covers or uncovers
    static void PauseCurrentScene() {
        const RunningTransition& running = s_Scenes.Running;
        bool isStopped = (running.Step == TransitionStep::Covering && !running.Transition->OldSceneRuns) ||
                         (running.Step == TransitionStep::Uncovering && !running.Transition->NewSceneRuns);

        if (s_Scenes.Current)
            s_Scenes.Current->SetPaused(s_Scenes.IsPaused || isStopped);
    }

    // A save already has their places
    static void PlaceArrivals(const std::vector<Entity>& arrived) {
        if (arrived.empty() || !s_Scenes.PlacesArrivals || s_Scenes.Entry.Reason == EntryReason::Load)
            return;

        Entity entryPoint = Scenes::GetEntryPoint();
        if (!entryPoint)
            return;

        for (Entity entity : arrived)
            entity.GetComponent<TransformComponent>().Translation = entryPoint.GetWorldTransform().Translation;
    }

    // The old scene is deleted last, so assets that both use stay loaded. A snapshot is restored once the old scene can't change storage any more
    void Scenes::EnterScene(const SceneSource& source, const SceneEntry& entry, const std::optional<StorageSnapshot>& snapshot) {
        s_Scenes.IsSwitching = true;

        Ref<Scene> old = s_Scenes.Current;
        if (old) {
            Events::Send(SceneLeaving { *old });
            old->StoreEntities();
            old->OnStop();
        }

        if (snapshot)
            Storage::Restore(*snapshot);

        s_Scenes.Current = source.File ? source.File->CreateScene() : CreateRef<Scene>(RenderPassSpecification());
        s_Scenes.CurrentName = source.Name;
        s_Scenes.Entry = entry;
        s_Scenes.EntryPointWarnings.clear();
        if (source.Build)
            source.Build(*s_Scenes.Current);
        std::vector<Entity> arrived = s_Scenes.Current->RememberEntities(source.Name);
        PlaceArrivals(arrived);

        s_Scenes.IsSwitching = false;

        Events::Send(SceneEntered { *s_Scenes.Current, s_Scenes.Entry, arrived });
        PauseCurrentScene();
        s_Scenes.Current->OnPlay();
    }

    void Scenes::Use(const std::vector<SceneFunction>& functions, const GUID& startScene) {
        s_Scenes.Functions.clear();
        s_Scenes.StartScene = startScene;

        for (const SceneFunction& function : functions) {
            if (function.Name.empty() || !function.Build)
                LOG_ERR("[Scene] The scene \"%s\" needs a name and a function, so it is ignored\n", function.Name.c_str());
            else if (Exists(function.Name))
                LOG_ERR("[Scene] Two scenes are called %s. The second function with that name, or the one beside a file, is ignored\n", function.Name.c_str());
            else
                s_Scenes.Functions.push_back(function);
        }
    }

    GUID Scenes::GetID(const std::string& name) {
        return GUID::FromName(SceneAsset::TypeName, name);
    }

    // Counts at the end of the frame. False if it is refused
    static bool RequestSwitch(const std::string& name, const SceneEntry& entry, const Ref<SceneTransition>& transition, const std::optional<StorageSnapshot>& snapshot = std::nullopt) {
        if (!Scenes::Exists(name)) {
            std::string closest = FindClosest(name, GetSceneNames());
            std::string hint = closest.empty() ? "" : LogStr::Closest + closest;
            LOG_ERR("[Scene] There is no scene called %s%s\n", name.c_str(), hint.c_str());
            return false;
        }

        if (Scenes::IsSwitching()) {
            LOG_WRN("[Scene] The switch to %s is ignored, because another one is on its way\n", name.c_str());
            return false;
        }

        s_Scenes.Wanted = { name, entry, transition ? transition : s_Scenes.UsualTransition, snapshot };

        return true;
    }

    void Scenes::SetTransition(const Ref<SceneTransition>& transition) {
        s_Scenes.UsualTransition = transition;
    }

    bool Scenes::Switch(const std::string& name, const SwitchOptions& options) {
        SceneEntry entry = { EntryReason::Switch, s_Scenes.CurrentName, options.EntryPoint, options.Values };
        std::optional<StorageSnapshot> snapshot;
        if (options.NewPlaythrough)
            snapshot = StorageSnapshot::MakeEmpty(Lifetime::Playthrough);

        return RequestSwitch(name, entry, options.Transition, snapshot);
    }

    static bool RequestStart(const Ref<SceneTransition>& transition, const std::optional<StorageSnapshot>& snapshot) {
        std::string name = FindSceneName(s_Scenes.StartScene);
        if (name.empty()) {
            LOG_ERR("[Scene] The project's start scene isn't there\n");
            return false;
        }

        return RequestSwitch(name, { EntryReason::Start }, transition, snapshot);
    }

    // The playthrough is emptied when the scenes are swapped, so the old scene can't leave anything in it
    bool Scenes::StartOver(const Ref<SceneTransition>& transition) {
        return RequestStart(transition, StorageSnapshot::MakeEmpty(Lifetime::Playthrough));
    }

    bool Scenes::Reload(const Ref<SceneTransition>& transition) {
        if (!s_Scenes.Current) {
            LOG_ERR("[Scene] There is no scene to reload\n");
            return false;
        }

        SceneEntry entry = s_Scenes.Entry;
        entry.Reason = EntryReason::Reload;

        return RequestSwitch(s_Scenes.CurrentName, entry, transition);
    }

    void Scenes::SetPlacesArrivals(bool placesArrivals) {
        s_Scenes.PlacesArrivals = placesArrivals;
    }

    bool Scenes::SwitchToSnapshot(const StorageSnapshot& snapshot, const Ref<SceneTransition>& transition) {
        std::optional<StoredScene> stored = snapshot.GetScene();
        if (!stored) {
            LOG_ERR("[Scene] The snapshot holds no scene. Take one of the playthrough while a scene is on\n");
            return false;
        }

        return RequestSwitch(stored->Name, stored->Entry, transition, snapshot);
    }

    // For a snapshot that holds no scene
    bool Scenes::ReloadWithSnapshot(const StorageSnapshot& snapshot, const Ref<SceneTransition>& transition) {
        SceneEntry entry = s_Scenes.Entry;
        entry.Reason = EntryReason::Load;

        return RequestSwitch(s_Scenes.CurrentName, entry, transition, snapshot);
    }

    // Until the scenes are swapped, storage still holds the game that is left
    bool Scenes::IsWaitingForSnapshot() {
        bool isCovering = s_Scenes.Running.Step == TransitionStep::Covering;
        return (s_Scenes.Wanted && s_Scenes.Wanted->Snapshot) || (isCovering && s_Scenes.Running.NextSnapshot);
    }

    // Until the new scene is there. While it is uncovered, the next switch can begin
    bool Scenes::IsSwitching() {
        return s_Scenes.IsSwitching || s_Scenes.Wanted || s_Scenes.Running.Step == TransitionStep::Covering;
    }

    Scene* Scenes::GetCurrent() {
        return s_Scenes.Current.get();
    }

    const std::string& Scenes::GetCurrentName() {
        return s_Scenes.CurrentName;
    }

    const SceneEntry& Scenes::GetEntry() {
        return s_Scenes.Entry;
    }

    // A view lists the newest first. Once an entry point was removed, the order can be another one
    static std::vector<Entity> FindEntryPoints(Scene& scene, const std::function<bool(Entity)>& isWanted) {
        auto view = scene.GetView<EntryPointComponent>();

        std::vector<Entity> found;
        for (auto handle = view.rbegin(); handle != view.rend(); ++handle) {
            if (isWanted({ *handle, &scene }))
                found.push_back({ *handle, &scene });
        }

        return found;
    }

    // Once in a visit, because a game asks for each entity that arrives
    static void WarnAboutEntryPoint(const std::string& problem) {
        if (s_Scenes.EntryPointWarnings.insert(problem).second)
            LOG_WRN("[Scene] %s has %s\n", s_Scenes.CurrentName.c_str(), problem.c_str());
    }

    Entity Scenes::GetEntryPoint() {
        if (!s_Scenes.Current)
            return {};

        const std::string& name = s_Scenes.Entry.EntryPoint;

        std::vector<Entity> found = FindEntryPoints(*s_Scenes.Current, [&](Entity point) { return !name.empty() && point.GetName() == name; });
        if (found.size() > 1)
            WarnAboutEntryPoint(std::to_string(found.size()) + LogStr::SameName + name + LogStr::OneCounts);
        if (!found.empty())
            return found.front();

        found = FindEntryPoints(*s_Scenes.Current, [](Entity point) { return point.GetComponent<EntryPointComponent>().IsDefault; });
        if (!name.empty())
            WarnAboutEntryPoint(LogStr::NoneCalled + name + (found.empty() ? LogStr::NoDefault : LogStr::DefaultCounts));
        if (found.size() > 1)
            WarnAboutEntryPoint(std::to_string(found.size()) + LogStr::Defaults + LogStr::OneCounts);

        return found.empty() ? Entity() : found.front();
    }

    void Scenes::StoreCurrent() {
        if (s_Scenes.Current)
            s_Scenes.Current->StoreEntities();
    }

    void Scenes::Start() {
        ApplySwitch();

        if (!s_Scenes.Current && s_Scenes.StartScene.IsValid() && RequestStart(nullptr, std::nullopt))
            ApplySwitch();
    }

    // A scene that switches as it is entered is never seen, so nothing is uncovered then
    static void MoveTransition(float ts) {
        RunningTransition& running = s_Scenes.Running;
        if (running.Step == TransitionStep::None || s_Scenes.Wanted)
            return;

        bool isCovering = running.Step == TransitionStep::Covering;
        float seconds = isCovering ? running.Transition->OutSeconds : running.Transition->InSeconds;
        float change = seconds > 0.0f ? ts / seconds : 1.0f;

        running.Covered = std::clamp(running.Covered + (isCovering ? change : -change), 0.0f, 1.0f);
    }

    // The first scene begins covered. A transition that is still uncovering is covered again from where it is
    static void StartTransition(const WantedSwitch& wanted, const SceneSource& source) {
        float covered = s_Scenes.Current ? s_Scenes.Running.Covered : 1.0f;
        s_Scenes.Running = { TransitionStep::Covering, wanted.Transition, covered, source, wanted.Entry, wanted.Snapshot };
        PauseCurrentScene();

        if (wanted.Transition->BlocksActions)
            Actions::Block(&s_Scenes);
        else
            Actions::Unblock(&s_Scenes);
    }

    static void EndTransition() {
        s_Scenes.Running = {};
        PauseCurrentScene();
        Actions::Unblock(&s_Scenes);
    }

    void Scenes::OnFixedUpdate(float dt) {
        if (s_Scenes.Current)
            s_Scenes.Current->OnFixedUpdateRuntime(dt);
    }

    void Scenes::OnUpdate(float ts) {
        MoveTransition(ts);

        if (s_Scenes.Current)
            s_Scenes.Current->OnUpdateRuntime(ts);
    }

    void Scenes::SetPaused(bool isPaused) {
        s_Scenes.IsPaused = isPaused;
        PauseCurrentScene();
    }

    bool Scenes::IsPaused() {
        return s_Scenes.IsPaused;
    }

    void Scenes::Draw() {
        if (s_Scenes.Current)
            s_Scenes.Current->OnDrawRuntime();
    }

    void Scenes::DrawTransition() {
        const RunningTransition& running = s_Scenes.Running;
        if (running.Step != TransitionStep::None)
            Renderer2D::DrawOnScreen([&](const Vec2f& screenSize) { running.Transition->Draw(running.Covered, screenSize); });
    }

    void Scenes::EnterWithoutTransition(const WantedSwitch& wanted, const SceneSource& source) {
        s_Scenes.Running = {};
        Actions::Block(&s_Scenes);
        EnterScene(source, wanted.Entry, wanted.Snapshot);
        Actions::Unblock(&s_Scenes);
    }

    // Runs after the frame is drawn, so the picture was fully covered once before the scene is swapped
    void Scenes::ApplySwitch() {
        std::optional<WantedSwitch> wanted = std::exchange(s_Scenes.Wanted, std::nullopt);
        std::optional<SceneSource> source = wanted ? LoadSceneSource(wanted->Name) : std::nullopt;
        if (source && wanted->Transition)
            StartTransition(*wanted, *source);
        else if (source)
            EnterWithoutTransition(*wanted, *source);

        RunningTransition& running = s_Scenes.Running;
        if (running.Step == TransitionStep::Covering && running.Covered >= 1.0f) {
            running.Step = TransitionStep::Uncovering;
            EnterScene(running.NextScene, running.NextEntry, running.NextSnapshot);
        } else if (running.Step == TransitionStep::Uncovering && running.Covered <= 0.0f) {
            EndTransition();
        }
    }

    void Scenes::Shutdown() {
        if (s_Scenes.Current)
            s_Scenes.Current->OnStop();

        if (s_Scenes.Running.Step != TransitionStep::None)
            EndTransition();

        s_Scenes = {};
    }
}
