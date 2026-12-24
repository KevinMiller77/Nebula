#include "ProjectCheck.h"

#include <algorithm>
#include <map>
#include <set>

#include <yaml-cpp/yaml.h>

#include <Actions/ActionSet.h>
#include <Asset/AssetFile.h>
#include <Asset/AssetRegistry.h>
#include <Asset/ShaderAsset.h>
#include <Asset/TextureAsset.h>
#include <Graphics/Material.h>
#include <Scene/SceneAsset.h>
#include <Utils/FileIO.h>
#include <Utils/Logging.h>

namespace Thane {
    static constexpr char s_OwnID[]        = "Id";

    static constexpr char s_ShapePoints[]  = "Points";
    static constexpr char s_ShapeTag[]     = "Tag";

    static constexpr char s_ProjectIcon[]  = "The project's icon";
    static constexpr char s_ProjectScene[] = "The project's start scene";
    static constexpr char s_ProjectSet[]   = "A set in the project's ActionSets";

    static constexpr const char* s_ShaderExtensions[] = { ShaderExtensions::Metal, ShaderExtensions::OpenGL };

    class ErrorCounter {
    public:
        ErrorCounter() {
            m_Sink = Log::AddSink([this](LogLevel level, const char*) { m_Count += level == LogLevel::Error; }, false);
        }

        ~ErrorCounter() { Log::RemoveSink(m_Sink); }

        size_t Get() const { return m_Count; }

    private:
        uint32_t m_Sink = 0;
        size_t m_Count = 0;
    };

    static void FindLinks(const YAML::Node& node, std::set<GUID>& links) {
        if (node.IsScalar()) {
            GUID id = GUID::FromString(node.Scalar());
            if (id.IsValid())
                links.insert(id);
        }

        if (node.IsSequence()) {
            for (const YAML::Node& item : node)
                FindLinks(item, links);
        }

        if (node.IsMap()) {
            for (const auto& entry : node) {
                if (entry.first.Scalar() != s_OwnID)
                    FindLinks(entry.second, links);
            }
        }
    }

    static void FindShapeTags(const YAML::Node& node, std::set<std::string>& tags) {
        if (node.IsMap() && node[s_ShapePoints] && node[s_ShapeTag])
            tags.insert(node[s_ShapeTag].Scalar());

        for (const auto& item : node)
            FindShapeTags(node.IsMap() ? item.second : item, tags);
    }

    static void CheckMaterial(const AssetEntry& material, const YAML::Node& data, const std::filesystem::path& folder, const AssetRegistry& registry) {
        std::set<GUID> links;
        FindLinks(data, links);

        for (const GUID& id : links) {
            const AssetEntry* entry = registry.Find(id);
            if (!entry || entry->Header.Type != ShaderAsset::TypeName)
                continue;

            Ref<ShaderAsset> shader = AssetFile::Load<ShaderAsset>(folder / std::filesystem::u8path(entry->Path));
            if (!shader)
                continue;

            for (const char* extension : s_ShaderExtensions) {
                const ShaderVersion* version = shader->FindVersion(extension);
                if (!version)
                    continue;

                for (const std::string& problem : Material::FindProblems(data, version->Parameters))
                    LOG_ERR("[Check] %s doesn't fit %s (%s): %s\n", material.Path.c_str(), entry->Path.c_str(), extension, problem.c_str());
            }
        }
    }

    static void CheckAsset(const AssetEntry& asset, const std::filesystem::path& folder, const AssetRegistry& registry, const CollisionTags& collision) {
        YAML::Node data;
        if (!AssetFile::ReadData(folder / std::filesystem::u8path(asset.Path), data))
            return;

        std::set<GUID> links;
        FindLinks(data, links);
        for (const GUID& link : links) {
            if (!registry.Find(link))
                LOG_ERR("[Check] %s needs an asset that is missing, with the ID %s\n", asset.Path.c_str(), link.ToString().c_str());
        }

        std::set<std::string> tags;
        FindShapeTags(data, tags);
        for (const std::string& tag : tags)
            collision.FindOrReport(tag, asset.Path);

        if (asset.Header.Type == Material::TypeName)
            CheckMaterial(asset, data, folder, registry);
    }

    static void CheckProjectLink(const char* what, const GUID& id, const char* type, const AssetRegistry& registry) {
        const AssetEntry* entry = registry.Find(id);
        if (id.IsValid() && (!entry || entry->Header.Type != type))
            LOG_ERR("[Check] %s should be a %s, but no %s has the ID %s\n", what, type, type, id.ToString().c_str());
    }

    static bool HasGamepadInput(const Action& action) {
        return std::any_of(action.Inputs.begin(), action.Inputs.end(), [](const ActionInput& input) {
            return input.Codes.front().Device == InputCode::DeviceKind::Gamepad;
        });
    }

    static void CheckActionSets(const std::filesystem::path& folder, const AssetRegistry& registry) {
        std::map<std::string, ActionKind> kinds;

        for (const AssetEntry& entry : registry.GetAll()) {
            if (entry.Header.Type != ActionSet::TypeName)
                continue;

            Ref<ActionSet> set = AssetFile::Load<ActionSet>(folder / std::filesystem::u8path(entry.Path));
            if (!set)
                continue;

            for (const Action& action : set->GetActions()) {
                ActionKind kind = kinds.insert({ action.Name, action.Kind }).first->second;
                if (kind != action.Kind)
                    LOG_ERR("[Check] The kind of %s is %s in %s, but %s in another set\n", action.Name.c_str(), ActionKindNames.at(action.Kind).c_str(), entry.Path.c_str(), ActionKindNames.at(kind).c_str());

                if (!HasGamepadInput(action))
                    LOG_WRN("[Check] No gamepad can reach %s in %s\n", action.Name.c_str(), entry.Path.c_str());
            }
        }
    }

    static void ScanFolder(const std::filesystem::path& folder, AssetRegistry& registry) {
        for (const std::filesystem::path& file : ListVisibleFiles(folder)) {
            if (!AssetFile::HasExtension(file))
                LOG_ERR("[Check] %s isn't an asset. Move it out of the asset folder\n", file.lexically_relative(folder).generic_u8string().c_str());
        }

        registry.Scan(folder, {});
    }

    size_t CountProblems(const ProjectSettings& project) {
        ErrorCounter errors;

        AssetRegistry registry;

        std::error_code error;
        std::filesystem::path folder = project.Folder / project.AssetFolder;
        if (std::filesystem::exists(folder, error))
            ScanFolder(folder, registry);

        CheckProjectLink(s_ProjectIcon, project.Icon, TextureAsset::TypeName, registry);
        CheckProjectLink(s_ProjectScene, project.StartScene, SceneAsset::TypeName, registry);
        for (const GUID& set : project.ActionSets)
            CheckProjectLink(s_ProjectSet, set, ActionSet::TypeName, registry);

        for (const AssetEntry& asset : registry.GetAll())
            CheckAsset(asset, folder, registry, project.Collision);

        CheckActionSets(folder, registry);

        return errors.Get();
    }
}
