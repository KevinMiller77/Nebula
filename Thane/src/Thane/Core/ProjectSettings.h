#pragma once

#include <filesystem>
#include <string>
#include <vector>

#include <Core/InputSettings.h>
#include <Math/Math.h>
#include <Physics/CollisionTags.h>
#include <Scene/SceneFunction.h>
#include <Utils/GUID.h>

namespace Thane {
    struct ProjectSettings {
        static constexpr uint32_t FormatVersion = 1;
        static constexpr char Extension[] = ".thane";

        std::string Name;

        std::filesystem::path Folder;
        std::filesystem::path AssetFolder = "assets";
        std::filesystem::path RawFolder;

        Vec2i WindowSize = { 1280, 720 };
        GUID Icon;

        std::vector<SceneFunction> Scenes;
        GUID StartScene;

        std::string StartSave;
        std::string PlayerFolder;

        std::vector<GUID> ActionSets;

        CollisionTags Collision;
        InputSettings Input;

        bool Save(const std::filesystem::path& file) const;
        static ProjectSettings Load(const std::filesystem::path& file);
    };
}
