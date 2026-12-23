#pragma once

#include <filesystem>
#include <string>

#include <Asset/ImportedAsset.h>
#include <Core/Ref.h>
#include <Graphics/Shader.h>
#include <Graphics/ShaderParameters.h>

namespace Thane {
    class ShaderAsset : public ImportedAsset {
    public:
        static constexpr const char* TypeName = "Shader";
        const char* GetTypeName() const override { return TypeName; }

        bool Import(const std::filesystem::path& source) override;
        bool ImportsOnlyEdits() const override { return true; }

        static std::string SourcePath(const std::string& source) { return source + Shader::FileExtension(); }

        const Ref<Shader>& GetShader();
        const ShaderParameters& GetParameters() const { return m_Parameters; }

        const std::filesystem::path& GetPathWithoutExtension() const { return m_PathWithoutExtension; }

        void Serialize(YAML::Node& data) const override;
        bool Deserialize(const YAML::Node& data, uint32_t version) override;

    private:
        std::filesystem::path m_PathWithoutExtension;
        ShaderParameters m_Parameters;

        Ref<Shader> m_Shader;
    };
}
