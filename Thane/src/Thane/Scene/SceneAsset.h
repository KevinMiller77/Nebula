#pragma once

#include <yaml-cpp/yaml.h>

#include <Asset/Asset.h>
#include <Core/Ref.h>
#include <Graphics/Framebuffer.h>
#include <Scene/Scene.h>

namespace Thane {
    class SceneAsset : public Asset {
    public:
        static constexpr const char* TypeName = "Scene";
        const char* GetTypeName() const override { return TypeName; }
        const char* GetExtension() const override { return AssetExtensions::Thicket; }

        Ref<Scene> CreateScene(const Ref<Framebuffer>& target = nullptr) const;
        void CopyFrom(Scene& scene);

        void Serialize(YAML::Node& data) const override;
        bool Deserialize(const YAML::Node& data, uint32_t version) override;

    private:
        YAML::Node m_Data;
    };
}
