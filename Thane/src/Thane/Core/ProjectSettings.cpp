#include "ProjectSettings.h"

#include <algorithm>
#include <array>
#include <map>
#include <set>

#include <yaml-cpp/yaml.h>

#include <Core/ThaneCommon.h>
#include <Math/MathYAML.h>
#include <Utils/FileIO.h>
#include <Utils/Logging.h>

namespace Thane {
    Str( Project     );
    Str( Name        );

    Str( AssetFolder );
    Str( RawFolder   );

    Str( WindowSize  );
    Str( Icon        );

    Str( StartScene  );
    Str( ActionSets  );
    Str( Collision   );

    Str( Tags        );
    Str( Block       );
    Str( Overlap     );
    Str( Ignore      );

    static constexpr const char* s_ProjectKeys[] = {
        Str::Project,     Str::Name,
        Str::AssetFolder, Str::RawFolder,
        Str::WindowSize,  Str::Icon,
        Str::StartScene,  Str::ActionSets,
        Str::Collision
    };

    static const std::pair<const char*, CollisionAnswer> s_AnswerKeys[] = {
        { Str::Block,   CollisionAnswer::Block },
        { Str::Overlap, CollisionAnswer::Overlap },
        { Str::Ignore,  CollisionAnswer::Ignore }
    };

    static constexpr char s_BrokenID[]     = "this isn't an ID";
    static constexpr char s_BrokenTag[]    = "this collision tag can't be used";
    static constexpr char s_BrokenAnswer[] = "this pair of collision tags already has another answer";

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

    static YAML::Node SaveCollision(const CollisionTags& tags) {
        const CollisionTags builtIn;
        const std::vector<std::string>& names = tags.GetNames();

        YAML::Node saved;
        for (size_t i = builtIn.GetNames().size(); i < names.size(); i++)
            saved[Str::Tags].push_back(names[i]);

        for (uint32_t first = 0; first < names.size(); first++) {
            for (uint32_t second = first; second < names.size(); second++) {
                CollisionAnswer usual = second < builtIn.GetNames().size() ? builtIn.GetAnswer(first, second) : CollisionAnswer::Ignore;
                CollisionAnswer answer = tags.GetAnswer(first, second);
                if (answer == usual)
                    continue;

                YAML::Node pair(std::vector<std::string> { names[first], names[second] });
                pair.SetStyle(YAML::EmitterStyle::Flow);

                for (const auto& [key, keyAnswer] : s_AnswerKeys) {
                    if (keyAnswer == answer)
                        saved[key].push_back(pair);
                }
            }
        }

        return saved;
    }

    static CollisionTags LoadCollision(const YAML::Node& saved) {
        CollisionTags tags;
        for (const YAML::Node& name : saved[Str::Tags]) {
            if (!tags.AddTag(name.as<std::string>()))
                throw YAML::RepresentationException(name.Mark(), s_BrokenTag);
        }

        std::map<std::set<std::string>, CollisionAnswer> answers;
        for (const auto& [key, answer] : s_AnswerKeys) {
            for (const YAML::Node& pair : saved[key]) {
                auto names = pair.as<std::array<std::string, 2>>();
                if (!tags.SetAnswer(names[0], names[1], answer))
                    throw YAML::RepresentationException(pair.Mark(), s_BrokenTag);

                if (answers.insert({ { names[0], names[1] }, answer }).first->second != answer)
                    throw YAML::RepresentationException(pair.Mark(), s_BrokenAnswer);
            }
        }

        return tags;
    }

    static void WarnAboutUnknownKeys(const std::filesystem::path& file, const YAML::Node& root) {
        for (const auto& entry : root) {
            std::string key = entry.first.as<std::string>();
            if (std::find(std::begin(s_ProjectKeys), std::end(s_ProjectKeys), key) == std::end(s_ProjectKeys))
                LOG_WRN("[Project] %s: %s isn't a setting, so it is ignored\n", file.u8string().c_str(), key.c_str());
        }
    }

    bool ProjectSettings::Save(const std::filesystem::path& file) const {
        YAML::Node root;
        root[Str::Project] = FormatVersion;
        root[Str::Name] = Name;

        root[Str::AssetFolder] = AssetFolder.generic_u8string();
        root[Str::RawFolder] = RawFolder.generic_u8string();

        root[Str::WindowSize] = WindowSize;
        if (Icon.IsValid())
            root[Str::Icon] = Icon.ToString();

        if (StartScene.IsValid())
            root[Str::StartScene] = StartScene.ToString();

        for (const GUID& set : ActionSets)
            root[Str::ActionSets].push_back(set.ToString());

        YAML::Node collision = SaveCollision(Collision);
        if (!collision.IsNull())
            root[Str::Collision] = collision;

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
            if (!root.IsMap() || !root[Str::Project]) {
                LogError(file, "isn't a project file");
                return {};
            }

            if (root[Str::Project].as<uint32_t>() > FormatVersion) {
                LogError(file, "was saved by a newer version of Thane");
                return {};
            }

            WarnAboutUnknownKeys(file, root);

            ProjectSettings project;
            project.Name = root[Str::Name].as<std::string>();

            project.AssetFolder = std::filesystem::u8path(root[Str::AssetFolder].as<std::string>());
            project.RawFolder = std::filesystem::u8path(root[Str::RawFolder].as<std::string>());

            project.WindowSize = root[Str::WindowSize].as<Vec2i>(project.WindowSize);
            project.Icon = ReadID(root[Str::Icon]);

            project.StartScene = ReadID(root[Str::StartScene]);
            for (const YAML::Node& set : root[Str::ActionSets])
                project.ActionSets.push_back(ReadID(set));

            if (root[Str::Collision])
                project.Collision = LoadCollision(root[Str::Collision]);

            std::error_code error;
            project.Folder = std::filesystem::absolute(file, error).parent_path();

            return project;
        } catch (const YAML::Exception& error) {
            LogError(file, error.what());
            return {};
        }
    }
}
