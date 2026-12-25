#include "SavedNames.h"

#include <algorithm>
#include <utility>

#include <yaml-cpp/yaml.h>

#include <Core/ThaneCommon.h>
#include <Utils/FileIO.h>
#include <Utils/Logging.h>

namespace Thane {
    Str( RenamedValue );
    Str( RenamedField );

    LogStr( New,     " (new: " );
    LogStr( NoTypes, "expected a list of names for each type" );

    static constexpr char s_FileStart[] = "# The names in saves and scene files. Thane adds new ones in Debug runs. Keep this file in git.\n# Delete a name when no save needs it any more.\n";

    using NamesByType = std::map<std::string, std::vector<std::string>>;

    std::map<std::string, SavedNames::NamedType> SavedNames::s_NewTypes;

    static std::string JoinNames(const std::vector<std::string>& names) {
        std::string joined;
        for (const std::string& name : names)
            joined += (joined.empty() ? "" : ", ") + name;

        return joined;
    }

    static std::vector<std::string> FindMissingNames(const std::vector<std::string>& names, const std::vector<std::string>& others) {
        std::vector<std::string> missing;
        for (const std::string& name : names) {
            if (std::ranges::find(others, name) == others.end())
                missing.push_back(name);
        }

        return missing;
    }

    static bool LoadNames(const std::filesystem::path& file, NamesByType& types) {
        std::error_code error;
        if (!std::filesystem::exists(file, error))
            return true;

        std::string text;
        if (!LoadFile(file, text))
            return false;

        try {
            const YAML::Node saved = YAML::Load(text);
            if (!saved.IsMap() && !saved.IsNull())
                throw YAML::RepresentationException(saved.Mark(), LogStr::NoTypes);

            for (const auto& type : saved) {
                std::vector<std::string>& names = types[type.first.as<std::string>()];
                if (!type.second.IsNull())
                    LoadValue(type.second, names);
            }

            return true;
        } catch (const YAML::Exception& problem) {
            LOG_ERR("[Storage] %s: %s\n", file.u8string().c_str(), problem.what());
            return false;
        }
    }

    // A type with lost names keeps its old list, or the next run would say nothing
    bool SavedNames::AddNewNames(const std::string& typeName, const NamedType& type, std::vector<std::string>& known) {
        const std::vector<std::string> names = type.GetNames();
        std::vector<std::string> added = FindMissingNames(names, known);
        std::vector<std::string> lost = FindMissingNames(known, names);
        std::erase_if(lost, type.IsRenamed);

        if (!lost.empty()) {
            std::string isNew = added.empty() ? "" : LogStr::New + JoinNames(added) + ")";
            LOG_WRN("[Storage] %s: %s is gone%s, so old saves lose it. Add %s, or delete the name from %s\n", typeName.c_str(), JoinNames(lost).c_str(), isNew.c_str(),
                    type.IsEnum ? Str::RenamedValue : Str::RenamedField, FileName);
            return false;
        }

        known.insert(known.end(), added.begin(), added.end());
        return !added.empty();
    }

    void SavedNames::UpdateFile(const std::filesystem::path& file) {
        if (s_NewTypes.empty())
            return;

        auto newTypes = std::exchange(s_NewTypes, {});
        NamesByType types;
        if (!LoadNames(file, types))
            return;

        bool isChanged = false;
        for (const auto& [name, type] : newTypes)
            isChanged |= AddNewNames(name, type, types[name]);

        if (isChanged)
            SaveFile(file, s_FileStart + YAML::Dump(SaveValue(types)) + '\n');
    }
}
