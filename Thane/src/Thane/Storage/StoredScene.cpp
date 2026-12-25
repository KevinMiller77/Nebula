#include "StoredScene.h"

#include <yaml-cpp/yaml.h>

#include <Core/ThaneCommon.h>
#include <Utils/TextYAML.h>

namespace Thane {
    Str( Scene      );
    Str( From       );
    Str( EntryPoint );
    Str( Values     );

    YAML::Node StoredScene::Save() const {
        YAML::Node saved;
        saved[Str::Scene] = Name;
        saved[Str::From] = Entry.From;
        saved[Str::EntryPoint] = Entry.EntryPoint;
        saved[Str::Values] = Entry.Values.Save();

        return saved;
    }

    StoredScene StoredScene::Load(const YAML::Node& saved) {
        SceneEntry entry = { EntryReason::Load, ReadText(saved[Str::From]), ReadText(saved[Str::EntryPoint]), Variables::Load(saved[Str::Values]) };
        return { ReadText(saved[Str::Scene]), entry };
    }
}
