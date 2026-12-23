#include "ShaderAsset.h"

#include <algorithm>

#include <yaml-cpp/yaml.h>

#include <Asset/AssetFile.h>
#include <Asset/AssetManager.h>
#include <Core/EngineAssets.h>
#include <Graphics/ShaderNames.h>
#include <Utils/FileIO.h>
#include <Utils/Logging.h>
#include <Utils/SHA256.h>

namespace Thane {
    namespace ShaderAssetKeys {
        constexpr char Source[]       = "Source";
        constexpr char EngineSource[] = "EngineSource";

        constexpr char CodeHash[]     = "CodeHash";
        constexpr char Parameters[]   = "Parameters";
        constexpr char Textures[]     = "Textures";
    }

    static constexpr const char* s_Extensions[] = { ShaderExtensions::Metal, ShaderExtensions::OpenGL };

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

    static std::string HashIgnoringLineEndings(const std::filesystem::path& path) {
        std::string code;
        if (!LoadFile(path, code))
            return "";

        code.erase(std::remove(code.begin(), code.end(), '\r'), code.end());

        return SHA256::ToHex(SHA256::Of(code));
    }

    static bool IsInside(const std::filesystem::path& relative) {
        return !relative.empty() && *relative.begin() != "..";
    }

    bool ShaderAsset::Import(const std::filesystem::path& source) {
        std::filesystem::path pathWithoutExtension = source.lexically_normal().replace_extension();
        Ref<Shader> shader = Compile(pathWithoutExtension);
        if (!shader)
            return false;

        if (pathWithoutExtension != m_PathWithoutExtension)
            MarkDirty();

        m_PathWithoutExtension = pathWithoutExtension;
        m_Shader = nullptr;
        UpdateOwnVersion(shader);

        return true;
    }

    const Ref<Shader>& ShaderAsset::GetShader() {
        if (m_Shader)
            return m_Shader;

        m_Shader = Compile(m_PathWithoutExtension);
        if (!m_Shader)
            return m_Shader;

        if (UpdateOwnVersion(m_Shader) && !GetFilePath().empty())
            AssetFile::Save(*this, GetFilePath());

        CheckOtherVersions();

        return m_Shader;
    }

    bool ShaderAsset::UpdateOwnVersion(const Ref<Shader>& shader) {
        std::string extension = Shader::FileExtension();
        ShaderVersion current = { HashIgnoringLineEndings(GetCodePath(extension)), ShaderParameters::Of(shader) };

        ShaderVersion& saved = m_Versions[extension];
        if (saved == current)
            return false;

        saved = current;
        MarkDirty();

        return true;
    }

    std::filesystem::path ShaderAsset::GetCodePath(const std::string& extension) const {
        return std::filesystem::u8path(m_PathWithoutExtension.u8string() + extension);
    }

    const ShaderVersion* ShaderAsset::FindVersion(const std::string& extension) const {
        auto found = m_Versions.find(extension);
        return found != m_Versions.end() ? &found->second : nullptr;
    }

    bool ShaderAsset::IsUpToDate(const std::string& extension) const {
        const ShaderVersion* version = FindVersion(extension);
        return version && version->CodeHash == HashIgnoringLineEndings(GetCodePath(extension));
    }

    void ShaderAsset::CheckOtherVersions() const {
        const ShaderVersion* own = FindVersion(Shader::FileExtension());

        for (const char* extension : s_Extensions) {
            std::error_code error;
            if (extension == Shader::FileExtension() || !std::filesystem::exists(GetCodePath(extension), error))
                continue;

            std::string other = GetCodePath(extension).u8string();
            if (!IsUpToDate(extension)) {
                LOG_WRN("[Shader] %s has changes that never ran on its own system, so it isn't checked\n", other.c_str());
                continue;
            }

            for (const std::string& difference : FindVersion(extension)->Parameters.FindDifferences(own->Parameters))
                LOG_ERR("[Shader] %s doesn't match %s: %s\n", m_Shader->GetPath().c_str(), other.c_str(), difference.c_str());
        }
    }

    void ShaderAsset::Serialize(YAML::Node& data) const {
        std::filesystem::path inEngine = m_PathWithoutExtension.lexically_relative(std::filesystem::u8path(EngineAssets::Root()));
        if (IsInside(inEngine))
            data[ShaderAssetKeys::EngineSource] = inEngine.generic_u8string();
        else
            data[ShaderAssetKeys::Source] = m_PathWithoutExtension.lexically_proximate(AssetManager::GetRawFolder()).generic_u8string();

        for (const auto& [extension, version] : m_Versions) {
            YAML::Node saved = data[extension];
            saved[ShaderAssetKeys::CodeHash] = version.CodeHash;

            for (const auto& [name, type] : version.Parameters.Values)
                saved[ShaderAssetKeys::Parameters][name] = ShaderParameters::GetTypeName(type);

            for (const std::string& name : version.Parameters.Textures)
                saved[ShaderAssetKeys::Textures].push_back(name);
        }
    }

    bool ShaderAsset::Deserialize(const YAML::Node& data, uint32_t version) {
        if (data[ShaderAssetKeys::EngineSource])
            m_PathWithoutExtension = EngineAssets::Path(data[ShaderAssetKeys::EngineSource].as<std::string>());
        else
            m_PathWithoutExtension = AssetManager::GetRawFolder() / std::filesystem::u8path(data[ShaderAssetKeys::Source].as<std::string>());
        m_PathWithoutExtension = m_PathWithoutExtension.lexically_normal();

        for (const char* extension : s_Extensions) {
            const YAML::Node saved = data[extension];
            if (!saved)
                continue;

            ShaderVersion& version = m_Versions[extension];
            version.CodeHash = saved[ShaderAssetKeys::CodeHash].as<std::string>();

            for (const auto& parameter : saved[ShaderAssetKeys::Parameters]) {
                ShaderUniformType type = ShaderParameters::GetType(parameter.second.as<std::string>());
                if (type == ShaderUniformType::None)
                    return false;

                version.Parameters.Values[parameter.first.as<std::string>()] = type;
            }

            for (const YAML::Node& name : saved[ShaderAssetKeys::Textures])
                version.Parameters.Textures.insert(name.as<std::string>());
        }

        return true;
    }
}
