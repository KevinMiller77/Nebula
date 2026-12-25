#include <doctest/doctest.h>

#include <array>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include <Storage/FieldsYAML.h>

using namespace Thane;

namespace Smithy {
    struct Sword {
        std::string Label;
        int Damage = 1;

        bool operator==(const Sword&) const = default;
    };
}

namespace {
    struct Count {
        int Number = 0;

        void Save(YAML::Node& data) const { data = "x" + std::to_string(Number); }
        void Load(const YAML::Node& data) { Number = std::stoi(data.Scalar().substr(1)); }

        bool operator==(const Count&) const = default;
    };

    struct Everything {
        bool IsOpen = false;
        int Gold = 0;
        uint64_t Seed = 0;
        uint8_t Level = 0;
        float Speed = 0.0f;
        std::string Label;

        Vec2f Place;
        Vec3f Color;

        std::vector<bool> Doors;
        std::vector<Smithy::Sword> Swords;
        std::map<std::string, Smithy::Sword> SwordsByOwner;
        std::map<int, float> Prices;
        std::array<int, 3> Digits = {};
        std::pair<uint8_t, float> Range;
        double Tiny = 1.0;

        Smithy::Sword Best;
        Count Kills;
    };

    struct Bag {
        int Gold = 5;
        std::vector<Smithy::Sword> Swords = { { "Old", 1 } };
        void* Window = nullptr;

        Unsaved( Window );
    };

    YAML::Node WriteAndRead(const YAML::Node& data) { return YAML::Load(YAML::Dump(data)); }
}

TEST_SUITE("Fields as YAML") {
    TEST_CASE("Every kind of field comes back") {
        Everything saved = { true, -4, 18446744073709551615ull, 200, 0.35f, "null" };
        saved.Place = { 1.5f, -2.0f };
        saved.Color = { 0.1f, 0.2f, 0.3f };
        saved.Doors = { true, false, true };
        saved.Swords = { { "Long", 7 }, { "", 2 } };
        saved.SwordsByOwner = { { "12", { "Short", 3 } } };
        saved.Prices = { { 4, 0.5f } };
        saved.Digits = { 1, 2, 3 };
        saved.Range = { 55, 1e-40f };
        saved.Tiny = 1e-310;
        saved.Best = { "Gold", 9 };
        saved.Kills = { 3 };

        YAML::Node data = WriteAndRead(SaveValue(saved));
        Everything loaded;
        LoadValue(data, loaded);

        CHECK(loaded.IsOpen);
        CHECK(loaded.Gold == -4);
        CHECK(loaded.Seed == 18446744073709551615ull);
        CHECK(loaded.Level == 200);
        CHECK(loaded.Speed == 0.35f);
        CHECK(loaded.Label == "null");
        CHECK(loaded.Place == saved.Place);
        CHECK(loaded.Color == saved.Color);
        CHECK(loaded.Doors == saved.Doors);
        CHECK(loaded.Swords == saved.Swords);
        CHECK(loaded.SwordsByOwner == saved.SwordsByOwner);
        CHECK(loaded.Prices == saved.Prices);
        CHECK(loaded.Digits == saved.Digits);
        CHECK(loaded.Range.first == 55);
        CHECK(loaded.Range.second == 0.0f);
        CHECK(loaded.Tiny == 0.0);
        CHECK(loaded.Best == saved.Best);
        CHECK(loaded.Kills == saved.Kills);
        CHECK(data["Kills"].Scalar() == "x3");
    }

    TEST_CASE("Empty lists and maps come back empty") {
        YAML::Node data = WriteAndRead(SaveValue(Everything()));
        Everything loaded;
        loaded.Swords = { { "Old", 1 } };
        loaded.Prices = { { 1, 1.0f } };
        LoadValue(data, loaded);
        CHECK(loaded.Swords.empty());
        CHECK(loaded.Prices.empty());
    }

    TEST_CASE("Order doesn't matter, a missing field stays, and an unknown one is left alone") {
        Smithy::Sword sword = { "Long", 7 };
        LoadValue(YAML::Load("{ Damage: 3, Label: Short }"), sword);
        CHECK(sword == Smithy::Sword { "Short", 3 });
        LoadValue(YAML::Load("{ Weight: 3 }"), sword);
        CHECK(sword == Smithy::Sword { "Short", 3 });

        CHECK_FALSE(SaveValue(Bag())["Window"]);
        Bag bag;
        LoadValue(YAML::Load("{ Gold: 6, Window: 4 }"), bag);
        CHECK(bag.Gold == 6);
        CHECK(bag.Swords.size() == 1);
        CHECK(bag.Window == nullptr);
    }

    TEST_CASE("A broken field is named") {
        for (const char* broken : { "Swords: [{ Damage: much }]", "Swords: [5]", "Swords: 5", "Swords: ", "Swords: { a: b }" }) {
            Bag bag;
            std::string message;
            try {
                LoadValue(YAML::Load(broken), bag);
            } catch (const YAML::Exception& error) {
                message = error.what();
            }
            CHECK(message.find("Swords") != std::string::npos);
        }

        Everything everything;
        for (const char* broken : { "Level: 256", "Level: -1", "Label: ", "Gold: 1.5", "Digits: 4", "Prices: [1]", "Range: [1]", "Kills: xyz", "5" })
            CHECK_THROWS_AS(LoadValue(YAML::Load(broken), everything), YAML::Exception);
    }
}
