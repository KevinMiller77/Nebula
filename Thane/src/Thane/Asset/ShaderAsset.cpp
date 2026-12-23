#include "ShaderAsset.h"

#include <yaml-cpp/yaml.h>

#include <Core/EngineAssets.h>
#include <Utils/Logging.h>

namespace Thane {
    namespace ShaderAssetKeys {
        constexpr char Source[]       = "Source";
        constexpr char EngineSource[] = "EngineSource";
        constexpr char Parameters[]   = "Parameters";
        constexpr char Textures[]     = "Textures";
    }

    static Ref<Shader> Compile(const std::filesystem::path& pathWithoutExtension) {
        std::string path = pathWithoutExtension.u8string();
        std::string source = ShaderAsset::SourcePath(path);

        std::error_code error;
        if (!std::filesystem::exists(std::filesystem::u8path(source), error)) {
            LOG_ERR("[Shader] There is no %s\n", source.c_str());
            return nullptr;
        }

        return Shader::Create(path);
    }

    static bool IsInside(const std::filesystem::path& relative) {
        return !relative.empty() && *relative.begin() != "..";
    }

    bool ShaderAsset::Import(const std::filesystem::path& source) {
        std::filesystem::path pathWithoutExtension = source.lexically_normal().replace_extension();
        Ref<Shader> shader = Compile(pathWithoutExtension);
        if (!shader)
            return false;

        ShaderParameters parameters = ShaderParameters::Of(shader);
        if (parameters != m_Parameters || pathWithoutExtension != m_PathWithoutExtension)
            MarkDirty();

        m_PathWithoutExtension = pathWithoutExtension;
        m_Parameters = parameters;
        m_Shader = shader;

        return true;
    }

    const Ref<Shader>& ShaderAsset::GetShader() {
        if (m_Shader)
            return m_Shader;

        m_Shader = Compile(m_PathWithoutExtension);
        if (!m_Shader)
            return m_Shader;

        for (const std::string& difference : m_Parameters.FindDifferences(ShaderParameters::Of(m_Shader)))
            LOG_ERR("[Shader] %s doesn't match %s: %s\n", m_Shader->GetPath().c_str(), GetFilePath().u8string().c_str(), difference.c_str());

        return m_Shader;
    }

    void ShaderAsset::Serialize(YAML::Node& data) const {
        std::filesystem::path inEngine = m_PathWithoutExtension.lexically_relative(std::filesystem::u8path(EngineAssets::Root()));
        if (IsInside(inEngine))
            data[ShaderAssetKeys::EngineSource] = inEngine.generic_u8string();
        else
            data[ShaderAssetKeys::Source] = m_PathWithoutExtension.lexically_proximate(GetFilePath().parent_path()).generic_u8string();

        for (const auto& [name, type] : m_Parameters.Values)
            data[ShaderAssetKeys::Parameters][name] = ShaderParameters::GetTypeName(type);

        for (const std::string& name : m_Parameters.Textures)
            data[ShaderAssetKeys::Textures].push_back(name);
    }

    bool ShaderAsset::Deserialize(const YAML::Node& data, uint32_t version) {
        if (data[ShaderAssetKeys::EngineSource])
            m_PathWithoutExtension = EngineAssets::Path(data[ShaderAssetKeys::EngineSource].as<std::string>());
        else
            m_PathWithoutExtension = GetFilePath().parent_path() / std::filesystem::u8path(data[ShaderAssetKeys::Source].as<std::string>());
        m_PathWithoutExtension = m_PathWithoutExtension.lexically_normal();

        for (const auto& parameter : data[ShaderAssetKeys::Parameters]) {
            ShaderUniformType type = ShaderParameters::GetType(parameter.second.as<std::string>());
            if (type == ShaderUniformType::None)
                return false;

            m_Parameters.Values[parameter.first.as<std::string>()] = type;
        }

        for (const YAML::Node& name : data[ShaderAssetKeys::Textures])
            m_Parameters.Textures.insert(name.as<std::string>());

        return true;
    }
}
