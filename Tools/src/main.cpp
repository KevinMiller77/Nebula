#include <cstdio>
#include <filesystem>
#include <functional>
#include <string>
#include <vector>

#include <Asset/AssetTypes.h>

#include "Commands.h"

using Arguments = std::vector<std::filesystem::path>;

struct Command {
    std::string Name;
    std::string Takes;
    std::string Does;

    size_t FewestArguments;
    size_t MostArguments;

    std::function<bool(const Arguments&)> Run;
};

static std::filesystem::path Second(const Arguments& arguments) {
    return arguments.size() > 1 ? arguments[1] : std::filesystem::path();
}

static const std::vector<Command> s_Commands = {
    { "new", "<name>", "Makes a folder with a small game that runs, and downloads Thane into it", 1, 1,
      [](const Arguments& arguments) { return Thane::Commands::New(arguments[0].u8string()); } },

    { "import", "<file> [to]", "Makes an asset from a picture, font, sound, mesh or folder of pictures", 1, 2,
      [](const Arguments& arguments) { return Thane::Commands::Import(arguments[0], Second(arguments)); } },

    { "reimport", "<asset> [file]", "Reads an asset's file again and keeps its ID", 1, 2,
      [](const Arguments& arguments) { return Thane::Commands::Reimport(arguments[0], Second(arguments)); } },

    { "copy", "<asset> <to>", "Copies an asset. Also gives a copy made in Finder or Explorer its own ID", 2, 2,
      [](const Arguments& arguments) { return Thane::Commands::Copy(arguments[0], arguments[1]); } },

    { "check", "[project]", "Lists what is broken in a project's assets", 0, 1,
      [](const Arguments& arguments) { return Thane::Commands::Check(arguments.empty() ? "" : arguments[0]); } },

    { "input", "[log folder]", "Opens a window that tests every key, button and stick you have", 0, 1,
      [](const Arguments& arguments) { return Thane::Commands::TestInput(arguments.empty() ? "input-tests" : arguments[0]); } },
};

static void PrintHelp() {
    printf("Thane's tools. In a project's folder, run:\n\n");
    for (const Command& command : s_Commands)
        printf("  thane %-9s %-18s %s\n", command.Name.c_str(), command.Takes.c_str(), command.Does.c_str());
}

int main(int count, char** values) {
    std::string name = count > 1 ? values[1] : "";
    Arguments arguments(values + (count > 1 ? 2 : count), values + count);

    for (const Command& command : s_Commands) {
        if (command.Name != name || arguments.size() < command.FewestArguments || arguments.size() > command.MostArguments)
            continue;

        Thane::AssetTypes::RegisterEngineTypes();

        return command.Run(arguments) ? 0 : 1;
    }

    PrintHelp();

    return name.empty() ? 0 : 1;
}
