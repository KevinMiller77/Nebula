#include "NewGame.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>

#include <Core/ProjectSettings.h>
#include <Core/VFS.h>
#include <Utils/FileIO.h>
#include <Utils/Logging.h>

namespace Thane {
    static constexpr char s_TargetMark[] = "@Target@";
    static constexpr char s_RawFolder[]  = "raw";

    static constexpr const char* s_TakenNames[] = { "thane", "thaneengine" };

    namespace TemplateFiles {
        constexpr char Main[]      = "src/main.cpp";
        constexpr char Premake[]   = "premake5.lua";

        constexpr char GitIgnore[] = "gitignore";
        constexpr char Hidden[]    = ".";
    }

    static constexpr const char* s_GitCommands[] = {
        "git init -q",
        "git submodule add https://github.com/KevinMiller77/Thane Thane",
        "git submodule update --init --recursive --depth 1",
    };

    static bool WriteTemplate(const std::filesystem::path& folder, const std::string& from, const std::string& to, const std::string& target) {
        std::string text;
        if (!LoadFile(std::filesystem::u8path(THANE_TEMPLATE_DIR) / from, text))
            return false;

        return SaveFile(folder / to, ReplaceAll(text, s_TargetMark, target));
    }

    std::string NewGame::TargetName(const std::string& name) {
        std::string target;
        std::copy_if(name.begin(), name.end(), std::back_inserter(target), [](unsigned char c) { return c < 128 && std::isalnum(c); });

        std::string lower = target;
        std::transform(lower.begin(), lower.end(), lower.begin(), [](unsigned char c) { return (char)std::tolower(c); });

        bool isTaken = std::find(std::begin(s_TakenNames), std::end(s_TakenNames), lower) != std::end(s_TakenNames);

        return isTaken ? "" : target;
    }

    bool NewGame::WriteFiles(const std::filesystem::path& folder, const std::string& name) {
        std::string target = TargetName(name);

        ProjectSettings project;
        project.Name = name;
        project.RawFolder = s_RawFolder;

        std::error_code error;
        std::filesystem::create_directories(folder / s_RawFolder, error);

        return project.Save(folder / (target + ProjectSettings::Extension)) &&
               WriteTemplate(folder, TemplateFiles::Main, TemplateFiles::Main, target) &&
               WriteTemplate(folder, TemplateFiles::Premake, TemplateFiles::Premake, target) &&
               WriteTemplate(folder, TemplateFiles::GitIgnore, std::string(TemplateFiles::Hidden) + TemplateFiles::GitIgnore, target);
    }

    bool NewGame::DownloadEngine(const std::filesystem::path& folder) {
        std::error_code error;
        std::filesystem::path before = std::filesystem::current_path(error);
        std::filesystem::current_path(folder, error);

        bool downloaded = !error && std::all_of(std::begin(s_GitCommands), std::end(s_GitCommands), [](const char* command) { return std::system(command) == 0; });
        std::filesystem::current_path(before, error);

        if (!downloaded) {
            LOG_ERR("[Tools] Couldn't download Thane. In %s, run:\n", folder.u8string().c_str());
            for (const char* command : s_GitCommands)
                LOG_NAKED("  %s\n", command);
        }

        return downloaded;
    }
}
