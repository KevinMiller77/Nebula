#include <doctest/doctest.h>

#include <array>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include <Storage/FieldsYAML.h>

#include "warning_log.h"

using namespace Thane;

namespace Shop {
    enum class LockState { Open, Closed, Locked };
    enum class Depth : int8_t { Cellar = -1, Ground, Attic = 127 };
    enum class Color : uint8_t { Red = 200, Last = 255 };
    enum class Word { Other, null, yes, Größe };
    enum Size { Small = 1, Large = 200 };
    enum class Element { Fire = 1, Ice = 2, Storm = 1000 };
    enum class Price : uint64_t { Low = 1, Highest = 18446744073709551615ull };

    struct Chest {
        LockState State = LockState::Closed;
        std::vector<LockState> Before;
        std::map<LockState, int> Counts;
        std::map<std::string, LockState> Others;
    };

    struct Vault {
        Chest Inner;
        std::vector<std::pair<LockState, int>> Pairs;
        std::vector<std::array<LockState, 2>> Doors;
        std::pair<int, LockState> Best = { 0, LockState::Closed };
    };
}

namespace {
    template<typename T>
    T SaveAndLoad(T value) {
        T loaded {};
        LoadValue(YAML::Load(YAML::Dump(SaveValue(value))), loaded);
        return loaded;
    }
}

TEST_SUITE("Enum names") {
    TEST_CASE("The names of an enum are found") {
        CHECK(GetEnumNames<Shop::LockState>() == EnumNames<Shop::LockState> {
            { Shop::LockState::Open, "Open" }, { Shop::LockState::Closed, "Closed" }, { Shop::LockState::Locked, "Locked" } });
        CHECK(GetEnumNames<Shop::Depth>() == EnumNames<Shop::Depth> {
            { Shop::Depth::Cellar, "Cellar" }, { Shop::Depth::Ground, "Ground" }, { Shop::Depth::Attic, "Attic" } });
        CHECK(GetEnumNames<Shop::Color>() == EnumNames<Shop::Color> { { Shop::Color::Red, "Red" }, { Shop::Color::Last, "Last" } });
        CHECK(GetEnumNames<Shop::Size>() == EnumNames<Shop::Size> { { Shop::Small, "Small" }, { Shop::Large, "Large" } });
        CHECK(GetEnumNames<Shop::Word>().at(Shop::Word::Größe) == "Größe");
    }

    TEST_CASE("The names are found in the texts of both compilers") {
        const std::vector<std::string> names = { "", "Open", "", "Closed" };
        CHECK(SplitEnumValues("const char *Thane::GetEnumValuesText() [Values = <(Box<int, float>::Lock)-1, Box<int, float>::Lock::Open, (Box<int, float>::Lock)1, Box<int, float>::Lock::Closed>]") == names);
        CHECK(SplitEnumValues("const char *__cdecl Thane::GetEnumValuesText<(enum Box<int,float>::Lock)0xffffffff,Box<int,float>::Lock::Open,(enum Box<int,float>::Lock)0x1,Box<int,float>::Lock::Closed>(void)") == names);
    }

    TEST_CASE("Commas inside brackets don't split a value") {
        CHECK(SplitEnumValues("const char *Thane::GetEnumValuesText() [Values = <Fight(int, int)::Stance::Low, (Fight(int, int)::Stance)1>]") == std::vector<std::string> { "Low", "" });
    }

    TEST_CASE("An enum is saved by name, wherever it is") {
        Shop::Chest chest = { Shop::LockState::Locked, { Shop::LockState::Open, Shop::LockState::Closed }, { { Shop::LockState::Locked, 3 } }, { { "Cellar", Shop::LockState::Locked } } };

        YAML::Node saved = SaveValue(chest);
        CHECK(saved["State"].Scalar() == "Locked");
        CHECK(saved["Counts"]["Locked"].Scalar() == "3");

        Shop::Chest loaded = SaveAndLoad(chest);
        CHECK(loaded.State == chest.State);
        CHECK(loaded.Before == chest.Before);
        CHECK(loaded.Counts == chest.Counts);
        CHECK(loaded.Others == chest.Others);
    }

    TEST_CASE("Names that mean something in YAML come back") {
        CHECK(SaveValue(Shop::Word::null).Scalar() == "null");
        CHECK(SaveValue(Shop::Word::yes).Scalar() == "yes");

        CHECK(SaveAndLoad(Shop::Word::null) == Shop::Word::null);
        CHECK(SaveAndLoad(Shop::Word::yes) == Shop::Word::yes);
        CHECK(SaveAndLoad(Shop::Word::Größe) == Shop::Word::Größe);
    }

    TEST_CASE("An unknown name leaves the field as it is, and is left out of lists and maps") {
        WarningLog warnings;
        Shop::Chest chest;
        LoadValue(YAML::Load("{ State: Sealed, Before: [Sealed, Open], Counts: { Sealed: 2, Open: 1 }, Others: { Attic: Sealed } }"), chest);

        CHECK(chest.State == Shop::LockState::Closed);
        CHECK(chest.Before == std::vector<Shop::LockState> { Shop::LockState::Open });
        CHECK(chest.Counts == std::map<Shop::LockState, int> { { Shop::LockState::Open, 1 } });
        CHECK(chest.Others.empty());
        CHECK(warnings.Warnings.size() == 4);
    }

    TEST_CASE("An unknown name inside a pair or an array leaves the whole item out") {
        Shop::Vault vault;
        LoadValue(YAML::Load("{ Pairs: [[Sealed, 1], [Locked, 2]], Doors: [[Open, Sealed], [Closed, Locked]], Best: [7, Sealed] }"), vault);

        CHECK(vault.Pairs == std::vector<std::pair<Shop::LockState, int>> { { Shop::LockState::Locked, 2 } });
        CHECK(vault.Doors == std::vector<std::array<Shop::LockState, 2>> { { Shop::LockState::Closed, Shop::LockState::Locked } });
        CHECK(vault.Best == std::pair { 7, Shop::LockState::Closed });
    }

    TEST_CASE("The warning names the field, and the line only when it is known") {
        WarningLog warnings;
        Shop::Vault vault;
        YAML::Node saved = YAML::Load("Best: [7, Open]\nInner:\n  State: Sealed\n");
        LoadValue(saved, vault);
        LoadValue(YAML::Clone(saved), vault);

        REQUIRE(warnings.Warnings.size() == 2);
        CHECK(warnings.Warnings[0].find("Shop::Vault.Inner.State: Shop::LockState has no value \"Sealed\", so it is left out (line 3)") != std::string::npos);
        CHECK(warnings.Warnings[1].find("line") == std::string::npos);
    }

    TEST_CASE("A value without a name is saved as its number, with one warning") {
        WarningLog warnings;
        auto both = static_cast<Shop::Element>((int)Shop::Element::Fire | (int)Shop::Element::Ice);
        CHECK(SaveValue(both).Scalar() == "3");
        CHECK(SaveAndLoad(both) == both);
        CHECK(SaveAndLoad(Shop::Element::Storm) == Shop::Element::Storm);
        CHECK(warnings.Warnings.size() == 1);
    }

    TEST_CASE("A number that doesn't fit is an unknown value") {
        Shop::Depth depth = Shop::Depth::Attic;
        LoadValue(YAML::Load("300"), depth);
        CHECK(depth == Shop::Depth::Attic);
        CHECK_THROWS_AS(LoadValue(YAML::Load("[Attic]"), depth), YAML::Exception);
    }

    TEST_CASE("A game can list more names, and the found ones stay") {
        ListEnumNames<Shop::Price>({ { Shop::Price::Highest, "Most" } });
        CHECK(SaveValue(Shop::Price::Highest).Scalar() == "Most");
        CHECK(SaveAndLoad(Shop::Price::Highest) == Shop::Price::Highest);
        CHECK(SaveValue(Shop::Price::Low).Scalar() == "Low");
        CHECK(SaveAndLoad(Shop::Price::Low) == Shop::Price::Low);
    }
}
