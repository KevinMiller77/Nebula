#include "Commands.h"

#include <cstdio>
#include <vector>

#include <Core/ProjectSettings.h>
#include <Utils/Logging.h>

#include "ProjectCheck.h"

namespace Thane {
    static std::filesystem::path FindProjectFile(const std::filesystem::path& start) {
        std::error_code error;
        std::filesystem::path place = std::filesystem::weakly_canonical(start.empty() ? "." : start, error);
        if (std::filesystem::is_regular_file(place, error) && place.extension() == ProjectSettings::Extension)
            return place;

        for (std::filesystem::path folder = place; ; folder = folder.parent_path()) {
            std::vector<std::filesystem::path> files;
            for (std::filesystem::directory_iterator file(folder, error), end; !error && file != end; file.increment(error)) {
                if (file->path().extension() == ProjectSettings::Extension && file->is_regular_file(error))
                    files.push_back(file->path());
            }

            if (files.size() == 1)
                return files[0];

            if (files.size() > 1) {
                LOG_ERR("[Tools] %s has more than one project. Name the one to use\n", folder.u8string().c_str());
                return {};
            }

            if (folder == folder.parent_path())
                break;
        }

        LOG_ERR("[Tools] There is no %s file in %s or above it\n", ProjectSettings::Extension, place.u8string().c_str());

        return {};
    }

    static bool LoadProject(const std::filesystem::path& start, ProjectSettings& project) {
        std::filesystem::path file = FindProjectFile(start);
        if (file.empty())
            return false;

        project = ProjectSettings::Load(file);

        return !project.Folder.empty();
    }

    bool Commands::Check(const std::filesystem::path& place) {
        ProjectSettings project;
        if (!LoadProject(place, project))
            return false;

        size_t problems = CountProblems(project);
        printf("%s has %zu problem%s\n", project.Name.c_str(), problems, problems == 1 ? "" : "s");

        return problems == 0;
    }
}
