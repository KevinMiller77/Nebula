#include "SceneAsset.h"

#include <yaml-cpp/yaml.h>

#include <Core/ThaneCommon.h>
#include <Math/MathYAML.h>
#include <Scene/SceneSerializer.h>
#include <Utils/TextYAML.h>

namespace Thane {
    Str( ClearColor );
    Str( Entities   );

    Ref<Scene> SceneAsset::CreateScene(const Ref<Framebuffer>& target) const {
        return SceneSerializer::Deserialize(m_Data, target);
    }

    void SceneAsset::CopyFrom(Scene& scene) {
        YAML::Node data;
        SceneSerializer::Serialize(scene, data);
        m_Data = data;

        MarkDirty();
    }

    void SceneAsset::Serialize(YAML::Node& data) const {
        for (const auto& entry : m_Data)
            data[entry.first] = entry.second;
    }

    bool SceneAsset::Deserialize(const YAML::Node& data, uint32_t version) {
        if (!data.IsMap())
            return false;

        SceneSerializer::ThrowIfEntitiesBroken(data[Str::Entities]);
        if (!IsMissing(data[Str::ClearColor]))
            data[Str::ClearColor].as<Vec4f>();

        m_Data = data;

        return true;
    }
}
