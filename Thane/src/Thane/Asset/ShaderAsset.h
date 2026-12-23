#pragma once

#include <filesystem>
#include <map>
#include <string>

#include <Asset/ImportedAsset.h>
#include <Core/Ref.h>
#include <Graphics/Shader.h>
#include <Graphics/ShaderParameters.h>

namespace Thane {
    struct ShaderVersion {
        std::string CodeHash;
        ShaderParameters Parameters;

        bool operator==(const ShaderVersion& other) const { return CodeHash == other.CodeHash && Parameters == other.Parameters; }
    };

    class ShaderAsset : public ImportedAsset {
    public:
        static constexpr const char* TypeName = "Shader";
        const char* GetTypeName() const override { return TypeName; }

        bool Import(const std::filesystem::path& source) override;

        static std::string SourcePath(const std::string& source) { return source + Shader::FileExtension(); }

        const Ref<Shader>& GetShader();

        const ShaderVersion* FindVersion(const std::string& extension) const;
        bool IsUpToDate(const std::string& extension) const;

        const std::filesystem::path& GetPathWithoutExtension() const { return m_PathWithoutExtension; }

        void Serialize(YAML::Node& data) const override;
        bool Deserialize(const YAML::Node& data, uint32_t version) override;

    private:
        std::filesystem::path GetCodePath(const std::string& extension) const;

        bool UpdateOwnVersion(const Ref<Shader>& shader);
        void CheckOtherVersions() const;

        std::filesystem::path m_PathWithoutExtension;
        std::map<std::string, ShaderVersion> m_Versions;

        Ref<Shader> m_Shader;
    };
}
