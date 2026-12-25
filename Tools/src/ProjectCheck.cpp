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
#include <Core/ThaneCommon.h>
#include <Graphics/Material.h>
#include <Graphics/TextLayout.h>
#include <Prompts/InputPrompts.h>
#include <Prompts/PromptSet.h>
#include <Scene/SceneAsset.h>
#include <Utils/FileIO.h>
#include <Utils/Logging.h>

namespace Thane {
    Str( Id       );

    Str( Entities   );
    Str( Components );
    Str( Children   );
    Str( EntryPoint );
    Str( IsDefault  );

    Str( Points   );
    Str( Tag      );

    Str( Text     );
    Str( RichText );

    Str( Texture  );
    Str( CellSize );
    Str( Cells    );

    LogStr( ProjectIcon,    "The project's icon" );
    LogStr( ProjectScene,   "The project's start scene" );
    LogStr( ProjectSet,     "A set in the project's ActionSets" );
    LogStr( ProjectPrompts, "A set in the project's Prompts" );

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
                if (entry.first.Scalar() != Str::Id)
                    FindLinks(entry.second, links);
            }
        }
    }

    static void FindShapeTags(const YAML::Node& node, std::set<std::string>& tags) {
        if (node.IsMap() && node[Str::Points] && node[Str::Tag])
            tags.insert(node[Str::Tag].Scalar());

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

    static void FindTextPrompts(const YAML::Node& node, std::set<std::string>& names) {
        if (node.IsMap() && node[Str::Text] && node[Str::Text].IsScalar() && node[Str::RichText] && node[Str::RichText].as<bool>(false)) {
            for (const std::string& name : FindPromptNames(node[Str::Text].Scalar()))
                names.insert(name);
        }

        for (const auto& item : node)
            FindTextPrompts(node.IsMap() ? item.second : item, names);
    }

    static void CheckTextPrompts(const std::filesystem::path& folder, const AssetRegistry& registry, const std::vector<std::string>& actions) {
        for (const AssetEntry& entry : registry.GetAll()) {
            YAML::Node data;
            if (entry.Header.Type != SceneAsset::TypeName || !AssetFile::ReadData(folder / std::filesystem::u8path(entry.Path), data))
                continue;

            std::set<std::string> names;
            FindTextPrompts(data, names);
            for (const std::string& name : names) {
                if (InputCode::FromName(name).IsKnown() || std::find(actions.begin(), actions.end(), name) != actions.end())
                    continue;

                if (actions.empty())
                    LOG_WRN("[Check] %s: a text has {%s}, and no action set in the asset folder has it. That is fine if the game makes its actions in code\n", entry.Path.c_str(), name.c_str());
                else
                    LOG_ERR("[Check] %s: a text has {%s}, which is no action or input. Did you mean {%s}?\n", entry.Path.c_str(), name.c_str(), InputPrompts::FindSimilarName(name, actions).c_str());
            }
        }
    }

    static Ref<TextureAsset> LoadSheet(const YAML::Node& data, const std::filesystem::path& folder, const AssetRegistry& registry) {
        if (!data[Str::Texture] || !data[Str::Texture].IsScalar())
            return nullptr;

        const AssetEntry* entry = registry.Find(GUID::FromString(data[Str::Texture].Scalar()));
        bool isTexture = entry && entry->Header.Type == TextureAsset::TypeName;
        return isTexture ? AssetFile::Load<TextureAsset>(folder / std::filesystem::u8path(entry->Path)) : nullptr;
    }

    static void CheckPromptSet(const AssetEntry& asset, const YAML::Node& data, const std::filesystem::path& folder, const AssetRegistry& registry) {
        int cellSize = data[Str::CellSize].as<int>(0);
        Ref<TextureAsset> sheet = LoadSheet(data, folder, registry);
        if (cellSize <= 0 || !sheet || !data[Str::Cells].IsMap()) {
            LOG_ERR("[Check] %s needs a Texture, a CellSize above zero, and Cells like Key.E: [4, 0]\n", asset.Path.c_str());
            return;
        }

        Ref<PromptSet> set = PromptSet::Create(sheet, cellSize);
        for (const auto& cell : data[Str::Cells]) {
            std::string name = cell.first.Scalar();
            InputCode input = InputCode::FromName(name);
            if (!input.IsKnown())
                LOG_ERR("[Check] %s: %s isn't an input. Did you mean %s?\n", asset.Path.c_str(), name.c_str(), InputCode::FindSimilarName(name).c_str());

            std::optional<PromptCell> place = PromptSet::ReadCell(cell.second);
            if (place)
                set->SetCell(input, *place);
            if (!place || !set->GetRegion(input))
                LOG_ERR("[Check] %s: %s needs a column and a row inside the sheet, like [4, 0], or [4, 0, 2] for a wide key\n", asset.Path.c_str(), name.c_str());
        }
    }

    static size_t CountDefaultEntryPoints(const YAML::Node& entities) {
        if (!entities || !entities.IsSequence())
            return 0;

        size_t count = 0;
        for (const YAML::Node& entity : entities) {
            if (!entity.IsMap())
                continue;

            const YAML::Node components = entity[Str::Components];
            const YAML::Node entryPoint = components.IsDefined() && components.IsMap() ? components[Str::EntryPoint] : YAML::Node();
            count += entryPoint.IsDefined() && entryPoint.IsMap() && entryPoint[Str::IsDefault].as<bool>(false);
            count += CountDefaultEntryPoints(entity[Str::Children]);
        }

        return count;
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

        bool isScene = asset.Header.Type == SceneAsset::TypeName && AssetFile::Load<SceneAsset>(folder / std::filesystem::u8path(asset.Path));
        if (isScene && CountDefaultEntryPoints(data[Str::Entities]) > 1)
            LOG_ERR("[Check] %s has more than one default entry point\n", asset.Path.c_str());

        if (asset.Header.Type == PromptSet::TypeName)
            CheckPromptSet(asset, data, folder, registry);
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

    static std::vector<std::string> CheckActionSets(const std::filesystem::path& folder, const AssetRegistry& registry) {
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

        std::vector<std::string> names;
        for (const auto& [name, kind] : kinds)
            names.push_back(name);

        return names;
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

        CheckProjectLink(LogStr::ProjectIcon, project.Icon, TextureAsset::TypeName, registry);
        CheckProjectLink(LogStr::ProjectScene, project.StartScene, SceneAsset::TypeName, registry);
        if (!project.StartScene.IsValid())
            LOG_WRN("[Check] The project has no start scene. That is fine if the game sets it in code\n");

        for (const GUID& set : project.ActionSets)
            CheckProjectLink(LogStr::ProjectSet, set, ActionSet::TypeName, registry);

        CheckProjectLink(LogStr::ProjectPrompts, project.Input.KeyboardPrompts, PromptSet::TypeName, registry);
        for (const auto& [kind, set] : project.Input.GamepadPrompts)
            CheckProjectLink(LogStr::ProjectPrompts, set, PromptSet::TypeName, registry);

        for (const AssetEntry& asset : registry.GetAll())
            CheckAsset(asset, folder, registry, project.Collision);

        std::vector<std::string> actions = CheckActionSets(folder, registry);
        CheckTextPrompts(folder, registry, actions);

        return errors.Get();
    }
}
