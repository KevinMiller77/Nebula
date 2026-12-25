#include <doctest/doctest.h>

#include <map>
#include <string>
#include <utility>
#include <vector>

#include <Scene/ComponentTypes.h>
#include <Storage/SavedNames.h>
#include <Storage/Storage.h>
#include <Utils/FileIO.h>

#include "error_log.h"
#include "temp_folder.h"
#include "warning_log.h"

using namespace Thane;

namespace Harbor {
    enum class Flag { White, Red };
    enum class Knot { Bowline, Hitch };
    enum class Sail { Up, Down };

    struct Rope { float Length = 1.0f; };

    struct Boat {
        std::map<Flag, std::vector<Rope>> Ropes;
        std::pair<Knot, Vec2f> Mooring;
        int Seats = 2;
        void* Window = nullptr;

        Unsaved( Window );
    };

    struct Crate { int Fish = 0; };
    struct Barrel { int Water = 0; };
    struct Net { int Holes = 0; };
    struct Lamp { int Oil = 0; };
    struct Pier { Sail Signal = Sail::Up; };
    struct Oar { int Blade = 0; };
    struct Hook { int Weight = 0; };

    enum class Tide { Low, Flood };
    struct Anchor { int Depth = 0; };
    struct Winch { int Turns = 0; };

    enum class Wind { Calm, Storm };
    struct Buoy { int Color = 0; };
    struct Ledger { int Debts = 0; };
    struct Dock { int Width = 0; };
    struct Gate { int Height = 0; };
}

namespace {
    struct Gull { int Eggs = 0; };

    struct NamesFile {
        TempFolder Folder;
        std::filesystem::path Path = Folder / SavedNames::FileName;

        NamesFile() { SavedNames::UpdateFile(Path); std::filesystem::remove(Path); }

        void Write(const std::string& text) const { REQUIRE(SaveFile(Path, text)); }

        std::string Read() const {
            std::string text;
            REQUIRE(LoadFile(Path, text));
            return text;
        }

        YAML::Node Load() const { return YAML::Load(Read()); }
    };

    std::string ToText(const YAML::Node& names) {
        std::string text;
        for (const YAML::Node& name : names)
            text += name.Scalar() + " ";

        return text;
    }
}

TEST_SUITE("Saved names") {
    TEST_CASE("A new type is written with all types inside it") {
        NamesFile file;
        SavedNames::Add<Harbor::Boat>();
        SavedNames::UpdateFile(file.Path);

        YAML::Node saved = file.Load();
        CHECK(ToText(saved["Harbor.Boat"]) == "Ropes Mooring Seats ");
        CHECK(ToText(saved["Harbor.Rope"]) == "Length ");
        CHECK(ToText(saved["Harbor.Flag"]) == "White Red ");
        CHECK(ToText(saved["Harbor.Knot"]) == "Bowline Hitch ");
        CHECK(saved.size() == 4);
    }

    TEST_CASE("New names are added, and other types in the file stay") {
        NamesFile file;
        file.Write("Harbor.Crate: []\nHarbor.Whale: [Song]\n");
        SavedNames::Add<Harbor::Crate>();
        SavedNames::UpdateFile(file.Path);

        CHECK(ToText(file.Load()["Harbor.Crate"]) == "Fish ");
        CHECK(ToText(file.Load()["Harbor.Whale"]) == "Song ");
    }

    TEST_CASE("A lost name is a warning, and the file waits for an answer") {
        NamesFile file;
        file.Write("Harbor.Barrel: [Wine]\n");
        SavedNames::Add<Harbor::Barrel>();

        WarningLog warnings;
        SavedNames::UpdateFile(file.Path);
        REQUIRE(warnings.Warnings.size() == 1);
        CHECK(warnings.Warnings[0].find("Harbor.Barrel: Wine is gone (new: Water)") != std::string::npos);
        CHECK(warnings.Warnings[0].find("RenamedField") != std::string::npos);
        CHECK(ToText(file.Load()["Harbor.Barrel"]) == "Wine ");
    }

    TEST_CASE("A renamed name is no warning, and stays in the file") {
        NamesFile file;
        file.Write("Harbor.Net: [Gaps]\nHarbor.Sail: [Raised, Down]\n");
        SavedNames::Add<Harbor::Net>();
        SavedNames::Add<Harbor::Pier>();
        RenamedField<Harbor::Net>("Gaps", "Holes");
        RenamedValue("Raised", Harbor::Sail::Up);

        WarningLog warnings;
        SavedNames::UpdateFile(file.Path);
        CHECK(warnings.Warnings.empty());
        CHECK(ToText(file.Load()["Harbor.Net"]) == "Gaps Holes ");
        CHECK(ToText(file.Load()["Harbor.Sail"]) == "Raised Down Up ");
    }

    TEST_CASE("A broken file is an error and stays as it is") {
        NamesFile file;
        file.Write("Harbor.Lamp: 3\n");
        SavedNames::Add<Harbor::Lamp>();

        ErrorLog errors;
        SavedNames::UpdateFile(file.Path);
        CHECK(errors.Errors.size() == 1);
        CHECK(file.Read() == "Harbor.Lamp: 3\n");
    }

    TEST_CASE("A type without names and an empty file are fine") {
        NamesFile file;
        file.Write("# Only a comment\n");
        SavedNames::Add<Harbor::Oar>();
        SavedNames::UpdateFile(file.Path);
        CHECK(ToText(file.Load()["Harbor.Oar"]) == "Blade ");

        file.Write("Harbor.Hook:\n");
        SavedNames::Add<Harbor::Hook>();
        SavedNames::UpdateFile(file.Path);
        CHECK(ToText(file.Load()["Harbor.Hook"]) == "Weight ");
    }

    TEST_CASE("Lost names don't hold up other types, and a lost value asks for RenamedValue") {
        NamesFile file;
        file.Write("Harbor.Tide: [Ebb, Neap, Flood]\n");
        SavedNames::Add<Harbor::Anchor>();
        SavedNames::Add<Harbor::Tide>();
        SavedNames::Add<Harbor::Winch>();
        RenamedValue("Ebb", Harbor::Tide::Low);

        WarningLog warnings;
        SavedNames::UpdateFile(file.Path);
        REQUIRE(warnings.Warnings.size() == 1);
        CHECK(warnings.Warnings[0].find("Harbor.Tide: Neap is gone (new: Low)") != std::string::npos);
        CHECK(warnings.Warnings[0].find("RenamedValue") != std::string::npos);

        CHECK(ToText(file.Load()["Harbor.Anchor"]) == "Depth ");
        CHECK(ToText(file.Load()["Harbor.Winch"]) == "Turns ");
        CHECK(ToText(file.Load()["Harbor.Tide"]) == "Ebb Neap Flood ");
    }

    TEST_CASE("Names that the game lists later are the ones in the file") {
        NamesFile file;
        SavedNames::Add<Harbor::Wind>();
        ListEnumNames<Harbor::Wind>({ { Harbor::Wind::Storm, "Gale" } });
        SavedNames::UpdateFile(file.Path);
        CHECK(ToText(file.Load()["Harbor.Wind"]) == "Calm Gale ");
    }

    TEST_CASE("Components and storage parts add their names") {
        NamesFile file;
        ComponentTypes::Register<Harbor::Buoy>("Buoy");
        Storage::Get(Lifetime::Run).GetPart<Harbor::Ledger>();
        SavedNames::UpdateFile(file.Path);
        Storage::Reset(Lifetime::Run);

        CHECK(ToText(file.Load()["Harbor.Buoy"]) == "Color ");
        CHECK(ToText(file.Load()["Harbor.Ledger"]) == "Debts ");
    }

    TEST_CASE("A file that has all names stays as it was written") {
        NamesFile file;
        const std::string text = "Harbor.Dock: [Width]   # by hand\n";
        file.Write(text);
        SavedNames::Add<Harbor::Dock>();
        SavedNames::UpdateFile(file.Path);
        CHECK(file.Read() == text);
    }

    TEST_CASE("A type is added once, and one without a name of its own is left out") {
        NamesFile file;
        SavedNames::Add<Harbor::Gate>();
        SavedNames::UpdateFile(file.Path);
        REQUIRE(std::filesystem::remove(file.Path));

        SavedNames::Add<Harbor::Gate>();
        SavedNames::Add<Gull>();
        SavedNames::UpdateFile(file.Path);
        CHECK_FALSE(std::filesystem::exists(file.Path));
    }
}
