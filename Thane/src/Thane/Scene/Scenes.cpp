#include "Scenes.h"

#include <algorithm>
#include <optional>
#include <utility>

#include <Asset/AssetManager.h>
#include <Events/Events.h>
#include <Scene/Scene.h>
#include <Scene/SceneAsset.h>
#include <Utils/Logging.h>
#include <Utils/StringOps.h>

namespace Thane {
    LogStr( Closest, ". The closest is " );

    struct SceneSource {
        std::string Name;
        std::function<void(Scene&)> Build;
        Ref<SceneAsset> File;
    };

    struct ScenesState {
        std::vector<SceneFunction> Functions;
        GUID StartScene;

        Ref<Scene> Current;
        std::string CurrentName;

        std::string WantedName;
        bool IsSwitching = false;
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

    static bool SceneExists(const std::string& name) {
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

    // The old scene is deleted last, so assets that both use stay loaded
    static void EnterScene(const SceneSource& source) {
        s_Scenes.IsSwitching = true;

        Ref<Scene> old = s_Scenes.Current;
        if (old) {
            Events::Send(SceneLeaving { *old });
            old->OnStop();
        }

        s_Scenes.Current = source.File ? source.File->CreateScene() : CreateRef<Scene>(RenderPassSpecification());
        s_Scenes.CurrentName = source.Name;
        if (source.Build)
            source.Build(*s_Scenes.Current);

        s_Scenes.IsSwitching = false;

        Events::Send(SceneEntered { *s_Scenes.Current });
        s_Scenes.Current->OnPlay();
    }

    void Scenes::Use(const std::vector<SceneFunction>& functions, const GUID& startScene) {
        s_Scenes.Functions.clear();
        s_Scenes.StartScene = startScene;

        for (const SceneFunction& function : functions) {
            if (function.Name.empty() || !function.Build)
                LOG_ERR("[Scene] The scene \"%s\" needs a name and a function, so it is ignored\n", function.Name.c_str());
            else if (SceneExists(function.Name))
                LOG_ERR("[Scene] Two scenes are called %s. The second function with that name, or the one beside a file, is ignored\n", function.Name.c_str());
            else
                s_Scenes.Functions.push_back(function);
        }
    }

    GUID Scenes::GetID(const std::string& name) {
        return GUID::FromName(SceneAsset::TypeName, name);
    }

    // Counts at the end of the frame. False if it is refused
    bool Scenes::Switch(const std::string& name) {
        if (!SceneExists(name)) {
            std::string closest = FindClosest(name, GetSceneNames());
            std::string hint = closest.empty() ? "" : LogStr::Closest + closest;
            LOG_ERR("[Scene] There is no scene called %s%s\n", name.c_str(), hint.c_str());
            return false;
        }

        if (s_Scenes.IsSwitching || !s_Scenes.WantedName.empty()) {
            LOG_WRN("[Scene] The switch to %s is ignored, because another one is on its way\n", name.c_str());
            return false;
        }

        s_Scenes.WantedName = name;

        return true;
    }

    bool Scenes::SwitchToStart() {
        std::string name = FindSceneName(s_Scenes.StartScene);
        if (name.empty()) {
            LOG_ERR("[Scene] The project's start scene isn't there\n");
            return false;
        }

        return Switch(name);
    }

    Scene* Scenes::GetCurrent() {
        return s_Scenes.Current.get();
    }

    const std::string& Scenes::GetCurrentName() {
        return s_Scenes.CurrentName;
    }

    void Scenes::Start() {
        bool hasOtherSwitch = !s_Scenes.WantedName.empty();
        if (s_Scenes.StartScene.IsValid() && !hasOtherSwitch)
            SwitchToStart();

        ApplySwitch();
    }

    void Scenes::OnFixedUpdate(float dt) {
        if (s_Scenes.Current)
            s_Scenes.Current->OnFixedUpdateRuntime(dt);
    }

    void Scenes::OnUpdate(float ts) {
        if (s_Scenes.Current)
            s_Scenes.Current->OnUpdateRuntime(ts);
    }

    void Scenes::Draw() {
        if (s_Scenes.Current)
            s_Scenes.Current->OnDrawRuntime();
    }

    void Scenes::ApplySwitch() {
        std::string name = std::exchange(s_Scenes.WantedName, {});
        if (name.empty())
            return;

        if (std::optional<SceneSource> source = LoadSceneSource(name))
            EnterScene(*source);
    }

    void Scenes::Shutdown() {
        if (s_Scenes.Current)
            s_Scenes.Current->OnStop();

        s_Scenes = {};
    }
}
