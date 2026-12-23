#include "ProjectSettings.h"

#include <yaml-cpp/yaml.h>

#include <Math/MathYAML.h>
#include <Utils/FileIO.h>
#include <Utils/Logging.h>

namespace Thane {
    namespace ProjectKeys {
        constexpr char Project[]     = "Project";
        constexpr char Name[]        = "Name";

        constexpr char AssetFolder[] = "AssetFolder";
        constexpr char RawFolder[]   = "RawFolder";

        constexpr char WindowSize[]  = "WindowSize";
        constexpr char Icon[]        = "Icon";

        constexpr char StartScene[]  = "StartScene";
    }

    static constexpr char s_BrokenID[] = "this isn't an ID";

    static void LogError(const std::filesystem::path& file, const std::string& problem) {
        LOG_ERR("[Project] %s: %s\n", file.u8string().c_str(), problem.c_str());
    }

    static GUID ReadID(const YAML::Node& node) {
        if (!node)
            return GUID();

        GUID id = GUID::FromString(node.as<std::string>());
        if (!id.IsValid())
            throw YAML::RepresentationException(node.Mark(), s_BrokenID);

        return id;
    }

    bool ProjectSettings::Save(const std::filesystem::path& file) const {
        YAML::Node root;
        root[ProjectKeys::Project] = FormatVersion;
        root[ProjectKeys::Name] = Name;

        root[ProjectKeys::AssetFolder] = AssetFolder.generic_u8string();
        root[ProjectKeys::RawFolder] = RawFolder.generic_u8string();

        root[ProjectKeys::WindowSize] = WindowSize;
        if (Icon.IsValid())
            root[ProjectKeys::Icon] = Icon.ToString();

        if (StartScene.IsValid())
            root[ProjectKeys::StartScene] = StartScene.ToString();

        YAML::Emitter out;
        out << root;

        return SaveFile(file, std::string(out.c_str()) + '\n');
    }

    ProjectSettings ProjectSettings::Load(const std::filesystem::path& file) {
        std::string text;
        if (!LoadFile(file, text))
            return {};

        try {
            const YAML::Node root = YAML::Load(text);
            if (!root.IsMap() || !root[ProjectKeys::Project]) {
                LogError(file, "isn't a project file");
                return {};
            }

            if (root[ProjectKeys::Project].as<uint32_t>() > FormatVersion) {
                LogError(file, "was saved by a newer version of Thane");
                return {};
            }

            ProjectSettings project;
            project.Name = root[ProjectKeys::Name].as<std::string>();

            project.AssetFolder = std::filesystem::u8path(root[ProjectKeys::AssetFolder].as<std::string>());
            project.RawFolder = std::filesystem::u8path(root[ProjectKeys::RawFolder].as<std::string>());

            project.WindowSize = root[ProjectKeys::WindowSize].as<Vec2i>(project.WindowSize);
            project.Icon = ReadID(root[ProjectKeys::Icon]);

            project.StartScene = ReadID(root[ProjectKeys::StartScene]);

            std::error_code error;
            project.Folder = std::filesystem::absolute(file, error).parent_path();

            return project;
        } catch (const YAML::Exception& error) {
            LogError(file, error.what());
            return {};
        }
    }
}
