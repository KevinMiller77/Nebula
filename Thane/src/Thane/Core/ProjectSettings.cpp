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
#include <Utils/StringOps.h>
#include <Utils/TextYAML.h>

namespace Thane {
    Str( Project     );
    Str( Name        );

    Str( AssetFolder );
    Str( RawFolder   );

    Str( WindowSize  );
    Str( Icon        );

    Str( StartScene   );
    Str( StartSave    );
    Str( PlayerFolder );

    Str( ActionSets  );
    Str( Collision   );
    Str( Input       );

    Str( Tags        );
    Str( Block       );
    Str( Overlap     );
    Str( Ignore      );

    Str( DeadZones   );
    Str( RestsUpTo   );
    Str( MovesFrom   );
    Str( FullFrom    );

    Str( PressPoints );
    Str( AxisSide    );
    Str( PressedFrom );
    Str( LetGoBelow  );

    Str( GamepadWithoutFocus );

    Str( Prompts     );
    Str( Keyboard    );

    static constexpr const char* s_ProjectKeys[] = {
        Str::Project,      Str::Name,
        Str::AssetFolder,  Str::RawFolder,
        Str::WindowSize,   Str::Icon,
        Str::StartScene,   Str::StartSave,
        Str::PlayerFolder, Str::ActionSets,
        Str::Collision,    Str::Input
    };

    static const std::pair<const char*, CollisionAnswer> s_AnswerKeys[] = {
        { Str::Block,   CollisionAnswer::Block },
        { Str::Overlap, CollisionAnswer::Overlap },
        { Str::Ignore,  CollisionAnswer::Ignore }
    };

    LogStr( BrokenID,     "this isn't an ID" );
    LogStr( BrokenName,   "this must be one name" );
    LogStr( BrokenTag,    "this collision tag can't be used" );
    LogStr( BrokenAnswer, "this pair of collision tags already has another answer" );
    LogStr( UnknownWord,  " isn't known here. Did you mean " );
    LogStr( NotTrueFalse, " must be true or false" );

    static void LogError(const std::filesystem::path& file, const std::string& problem) {
        LOG_ERR("[Project] %s: %s\n", file.u8string().c_str(), problem.c_str());
    }

    static GUID ReadID(const YAML::Node& node) {
        if (!node)
            return GUID();

        GUID id = GUID::FromString(node.as<std::string>());
        if (!id.IsValid())
            throw YAML::RepresentationException(node.Mark(), LogStr::BrokenID);

        return id;
    }

    static std::string ReadTextOrThrow(const YAML::Node& node) {
        if (!IsMissing(node) && !node.IsScalar())
            throw YAML::RepresentationException(node.Mark(), LogStr::BrokenName);

        return ReadText(node);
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
                throw YAML::RepresentationException(name.Mark(), LogStr::BrokenTag);
        }

        std::map<std::set<std::string>, CollisionAnswer> answers;
        for (const auto& [key, answer] : s_AnswerKeys) {
            for (const YAML::Node& pair : saved[key]) {
                auto names = pair.as<std::array<std::string, 2>>();
                if (!tags.SetAnswer(names[0], names[1], answer))
                    throw YAML::RepresentationException(pair.Mark(), LogStr::BrokenTag);

                if (answers.insert({ { names[0], names[1] }, answer }).first->second != answer)
                    throw YAML::RepresentationException(pair.Mark(), LogStr::BrokenAnswer);
            }
        }

        return tags;
    }

    static void CheckInputKeys(const YAML::Node& saved, const std::vector<std::string>& known) {
        for (const auto& entry : saved) {
            std::string key = entry.first.as<std::string>();
            if (std::find(known.begin(), known.end(), key) == known.end())
                throw YAML::RepresentationException(entry.first.Mark(), key + LogStr::UnknownWord + FindClosest(key, known));
        }
    }

    static void LoadNumber(const YAML::Node& saved, float& number) {
        if (saved)
            number = saved.as<float>();
    }

    static YAML::Node SaveDeadZone(const DeadZone& zone) {
        YAML::Node saved;
        saved.SetStyle(YAML::EmitterStyle::Flow);
        saved[Str::RestsUpTo] = zone.RestsUpTo;
        saved[Str::MovesFrom] = zone.MovesFrom;
        saved[Str::FullFrom] = zone.FullFrom;

        return saved;
    }

    static DeadZone LoadDeadZone(const YAML::Node& saved) {
        CheckInputKeys(saved, { Str::RestsUpTo, Str::MovesFrom, Str::FullFrom });

        DeadZone zone;
        LoadNumber(saved[Str::RestsUpTo], zone.RestsUpTo);
        LoadNumber(saved[Str::MovesFrom], zone.MovesFrom);
        LoadNumber(saved[Str::FullFrom], zone.FullFrom);

        return zone;
    }

    static YAML::Node SavePressPoint(const PressPoint& point) {
        YAML::Node saved;
        saved.SetStyle(YAML::EmitterStyle::Flow);
        saved[Str::PressedFrom] = point.PressedFrom;
        saved[Str::LetGoBelow] = point.LetGoBelow;

        return saved;
    }

    static PressPoint LoadPressPoint(const YAML::Node& saved) {
        CheckInputKeys(saved, { Str::PressedFrom, Str::LetGoBelow });

        PressPoint point;
        LoadNumber(saved[Str::PressedFrom], point.PressedFrom);
        LoadNumber(saved[Str::LetGoBelow], point.LetGoBelow);

        return point;
    }

    static YAML::Node SavePrompts(const InputSettings& input) {
        YAML::Node saved;
        if (input.KeyboardPrompts.IsValid())
            saved[Str::Keyboard] = input.KeyboardPrompts.ToString();

        for (const auto& [kind, set] : input.GamepadPrompts) {
            if (set.IsValid())
                saved[GamepadKindNames.at(kind)] = set.ToString();
        }

        return saved;
    }

    static void LoadPrompts(const YAML::Node& saved, InputSettings& input) {
        std::vector<std::string> known = { Str::Keyboard };
        for (const auto& [kind, name] : GamepadKindNames) {
            known.push_back(name);
            if (saved[name])
                input.GamepadPrompts[kind] = ReadID(saved[name]);
        }

        CheckInputKeys(saved, known);
        input.KeyboardPrompts = ReadID(saved[Str::Keyboard]);
    }

    static YAML::Node SaveInputSettings(const InputSettings& input) {
        YAML::Node saved;
        for (const auto& [code, zone] : input.DeadZones)
            saved[Str::DeadZones][code.GetName()] = SaveDeadZone(zone);

        for (const auto& [code, point] : input.PressPoints)
            saved[Str::PressPoints][code.GetName()] = SavePressPoint(point);

        const PressPoint usual;
        if (input.AxisSide.PressedFrom != usual.PressedFrom || input.AxisSide.LetGoBelow != usual.LetGoBelow)
            saved[Str::AxisSide] = SavePressPoint(input.AxisSide);

        if (input.GamepadWithoutFocus)
            saved[Str::GamepadWithoutFocus] = true;

        YAML::Node prompts = SavePrompts(input);
        if (!prompts.IsNull())
            saved[Str::Prompts] = prompts;

        return saved;
    }

    static InputCode LoadInputCode(const YAML::Node& saved) {
        std::string name = saved.as<std::string>();
        InputCode code = InputCode::FromName(name);
        if (!code.IsKnown())
            throw YAML::RepresentationException(saved.Mark(), name + LogStr::UnknownWord + InputCode::FindSimilarName(name));

        return code;
    }

    static bool LoadBool(const YAML::Node& saved, const std::string& key) {
        bool value = false;
        if (!YAML::convert<bool>::decode(saved[key], value))
            throw YAML::RepresentationException(saved[key].Mark(), key + LogStr::NotTrueFalse);

        return value;
    }

    static InputSettings LoadInputSettings(const YAML::Node& saved) {
        CheckInputKeys(saved, { Str::DeadZones, Str::PressPoints, Str::AxisSide, Str::GamepadWithoutFocus, Str::Prompts });

        InputSettings input;
        for (const auto& entry : saved[Str::DeadZones])
            input.DeadZones[LoadInputCode(entry.first)] = LoadDeadZone(entry.second);

        for (const auto& entry : saved[Str::PressPoints])
            input.PressPoints[LoadInputCode(entry.first)] = LoadPressPoint(entry.second);

        if (saved[Str::AxisSide])
            input.AxisSide = LoadPressPoint(saved[Str::AxisSide]);

        if (saved[Str::GamepadWithoutFocus])
            input.GamepadWithoutFocus = LoadBool(saved, Str::GamepadWithoutFocus);

        if (saved[Str::Prompts])
            LoadPrompts(saved[Str::Prompts], input);

        std::vector<std::string> problems = input.FindProblems();
        if (!problems.empty())
            throw YAML::RepresentationException(saved.Mark(), problems.front());

        return input;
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

        if (!StartSave.empty())
            root[Str::StartSave] = StartSave;
        if (!PlayerFolder.empty())
            root[Str::PlayerFolder] = PlayerFolder;

        for (const GUID& set : ActionSets)
            root[Str::ActionSets].push_back(set.ToString());

        YAML::Node collision = SaveCollision(Collision);
        if (!collision.IsNull())
            root[Str::Collision] = collision;

        YAML::Node input = SaveInputSettings(Input);
        if (!input.IsNull())
            root[Str::Input] = input;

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
            project.StartSave = ReadTextOrThrow(root[Str::StartSave]);
            project.PlayerFolder = ReadTextOrThrow(root[Str::PlayerFolder]);

            for (const YAML::Node& set : root[Str::ActionSets])
                project.ActionSets.push_back(ReadID(set));

            if (root[Str::Collision])
                project.Collision = LoadCollision(root[Str::Collision]);

            if (root[Str::Input])
                project.Input = LoadInputSettings(root[Str::Input]);

            std::error_code error;
            project.Folder = std::filesystem::absolute(file, error).parent_path();

            return project;
        } catch (const YAML::Exception& error) {
            LogError(file, error.what());
            return {};
        }
    }
}
