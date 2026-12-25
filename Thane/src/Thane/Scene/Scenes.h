#pragma once

#include <string>
#include <vector>

#include <Scene/SceneEvents.h>
#include <Scene/SceneFunction.h>
#include <Utils/GUID.h>

namespace Thane {
    class Scenes {
    public:
        static void Use(const std::vector<SceneFunction>& functions, const GUID& startScene);
        static GUID GetID(const std::string& name);

        static bool Switch(const std::string& name);
        static bool SwitchToStart();

        static Scene* GetCurrent();
        static const std::string& GetCurrentName();

        static void Start();
        static void OnFixedUpdate(float dt);
        static void OnUpdate(float ts);
        static void Draw();
        static void ApplySwitch();
        static void Shutdown();
    };
}
