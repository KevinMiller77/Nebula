#include <doctest/doctest.h>

#include <string>
#include <vector>

#include <yaml-cpp/yaml.h>

#include <Core/ThaneCommon.h>
#include <Storage/Storage.h>

#include "error_log.h"

using namespace Thane;

namespace Shop {
    struct Bag {
        int Coins = 0;
    };
}

namespace StorageTests {
    struct Garage {
        std::vector<std::string> Cars;
        int Doors = 1;
    };

    struct Bag {
        int Gold = 0;
        std::vector<std::string> Items;
    };
}

using namespace StorageTests;

namespace {
    Str( Temple );
    Str( Door   );
    Str( Beach  );

    Str( Points );
    Str( Parts  );

    Str( Changed );
    Str( Values  );
    Str( Opened  );

    struct EmptyStorage {
        ~EmptyStorage() { Storage::Shutdown(); }
    };

    std::vector<Storage*> GetStorageOfEachKind() {
        std::vector<Storage*> all;
        for (Lifetime lifetime : { Lifetime::Run, Lifetime::Playthrough, Lifetime::Profile }) {
            all.push_back(&Storage::Get(lifetime));
            all.push_back(&Storage::GetForScene(Str::Temple, lifetime));
            all.push_back(&Storage::GetForScene(Str::Beach, lifetime));
        }

        return all;
    }

    YAML::Node WriteAndRead(const YAML::Node& data) { return YAML::Load(YAML::Dump(data)); }
}

TEST_SUITE("Storage") {
    TEST_CASE("Each reach and lifetime keeps its own values and parts") {
        EmptyStorage empty;
        std::vector<Storage*> all = GetStorageOfEachKind();
        for (size_t i = 0; i < all.size(); i++) {
            CHECK(all[i]->Save().size() == 0);
            all[i]->GetValues().Set(Str::Points, (int)i);
            all[i]->GetPart<Garage>().Cars = { std::to_string(i) };
        }

        CHECK(GetStorageOfEachKind() == all);
        for (size_t i = 0; i < all.size(); i++) {
            CHECK(all[i]->GetValues().Get(Str::Points, -1) == (int)i);
            CHECK(all[i]->GetPart<Garage>().Cars == std::vector { std::to_string(i) });
        }
    }

    TEST_CASE("A reset empties one lifetime with its scenes, or one storage alone") {
        EmptyStorage empty;
        for (Storage* storage : GetStorageOfEachKind())
            storage->GetValues().Set(Str::Points, 1);

        Storage::Reset(Lifetime::Playthrough);
        Storage::GetForScene(Str::Temple, Lifetime::Profile).Reset();

        std::vector<bool> isEmpty;
        for (Storage* storage : GetStorageOfEachKind())
            isEmpty.push_back(storage->Save().size() == 0);
        CHECK(isEmpty == std::vector { false, false, false, true, true, true, false, true, false });
    }

    TEST_CASE("A part stays where it is through a reset and a load") {
        EmptyStorage empty;
        Storage& storage = Storage::Get(Lifetime::Playthrough);
        Garage& garage = storage.GetPart<Garage>();
        garage.Cars = { "Truck" };
        YAML::Node saved = WriteAndRead(storage.Save());

        Storage::Reset(Lifetime::Playthrough);
        CHECK(garage.Cars.empty());
        CHECK(&storage.GetPart<Garage>() == &garage);

        REQUIRE(storage.Load(saved));
        CHECK(garage.Cars == std::vector<std::string> { "Truck" });
        REQUIRE(storage.Load(YAML::Load("{}")));
        CHECK(garage.Cars.empty());
    }

    TEST_CASE("A reset, a load and the end of the app drop loaded parts nobody asked for") {
        EmptyStorage empty;
        YAML::Node saved = YAML::Load("{ Values: { Points: 2 }, Parts: { StorageTests.Garage: { Cars: [Truck] } } }");
        Storage& storage = Storage::Get(Lifetime::Playthrough);
        REQUIRE(storage.Load(saved));
        storage.Reset();
        CHECK(storage.Save().size() == 0);

        REQUIRE(storage.Load(saved));
        REQUIRE(storage.Load(YAML::Load("{ Values: , Parts: , Changed: , Removed: }")));
        CHECK(storage.Save().size() == 0);

        REQUIRE(storage.Load(saved));
        Storage::Shutdown();
        CHECK(Storage::Get(Lifetime::Playthrough).Save().size() == 0);
    }

    TEST_CASE("A loaded part waits until the game asks for it") {
        EmptyStorage empty;
        Storage& storage = Storage::Get(Lifetime::Playthrough);
        REQUIRE(storage.Load(YAML::Load("Parts: { StorageTests.Bag: { Gold: 5 } }")));
        CHECK(storage.Save()[Str::Parts]["StorageTests.Bag"]["Gold"].as<int>() == 5);

        Bag& bag = storage.GetPart<Bag>();
        CHECK(bag.Gold == 5);

        bag.Gold = 6;
        CHECK(storage.Save()[Str::Parts]["StorageTests.Bag"]["Gold"].as<int>() == 6);
    }

    TEST_CASE("Parts with one name in two namespaces are two parts") {
        EmptyStorage empty;
        ErrorLog errors;
        Storage& storage = Storage::Get(Lifetime::Playthrough);
        storage.GetPart<Shop::Bag>().Coins = 2;
        storage.GetPart<Bag>().Gold = 3;

        YAML::Node parts = storage.Save()[Str::Parts];
        CHECK(parts["Shop.Bag"]["Coins"].as<int>() == 2);
        CHECK(parts["StorageTests.Bag"]["Gold"].as<int>() == 3);
        CHECK(errors.Errors.empty());
    }

    TEST_CASE("Values and parts come back from YAML") {
        EmptyStorage empty;
        Storage& storage = Storage::Get(Lifetime::Playthrough);
        storage.GetValues().Set(Str::Points, 12);
        storage.GetPart<Garage>().Cars = { "Truck" };
        YAML::Node saved = WriteAndRead(storage.Save());

        storage.Reset();
        REQUIRE(storage.Load(saved));
        CHECK(storage.GetValues().Get(Str::Points, 0) == 12);
        CHECK(YAML::Dump(storage.Save()) == YAML::Dump(saved));
        CHECK(storage.GetPart<Garage>().Cars == std::vector<std::string> { "Truck" });
        CHECK(YAML::Dump(storage.Save()) == YAML::Dump(saved));
    }

    TEST_CASE("What is stored about entities comes back from YAML, and a reset drops it") {
        EmptyStorage empty;
        Storage& storage = Storage::GetForScene(Str::Temple, Lifetime::Playthrough);
        YAML::Node saved = YAML::Load("Changed:\n  Door:\n    Values:\n      Opened: true\nRemoved:\n  - 7f3c9a1e-5b2d-4c11-9e0a-3d6f2b8c4a71\n  - 7f3c9a1e-5b2d-4c11-9e0a-3d6f2b8c4a72");
        REQUIRE(storage.Load(saved));
        const std::string text = YAML::Dump(saved);
        CHECK(YAML::Dump(WriteAndRead(storage.Save())) == text);

        saved[Str::Changed][Str::Door][Str::Values][Str::Opened] = false;
        storage.Save()[Str::Changed][Str::Door][Str::Values][Str::Opened] = false;
        CHECK(YAML::Dump(storage.Save()) == text);

        storage.Reset();
        CHECK(storage.Save().size() == 0);
    }

    TEST_CASE("A part this version doesn't know is saved again") {
        EmptyStorage empty;
        Storage& storage = Storage::Get(Lifetime::Playthrough);
        YAML::Node saved = YAML::Load("Parts: { Boats: { Count: 3 } }");
        REQUIRE(storage.Load(saved));
        CHECK(storage.Save()[Str::Parts]["Boats"]["Count"].as<int>() == 3);
    }

    TEST_CASE("A broken part starts empty, and broken data is refused") {
        EmptyStorage empty;
        ErrorLog errors;
        Storage& storage = Storage::Get(Lifetime::Playthrough);
        REQUIRE(storage.Load(YAML::Load("{ Values: { Points: 2 }, Parts: { StorageTests.Garage: { Cars: 7 } } }")));
        CHECK(storage.GetPart<Garage>().Cars.empty());
        CHECK(errors.Errors.size() == 1);

        for (const char* broken : { "[]", "Values: 5", "Parts: [1]", "Changed: [1]", "Removed: Coin", "Changed: { [Door]: {} }", "Removed: [Coin]", "Removed: [7f3c9a1e-5b2d-4c11-9e0a-3d6f2b8c4a71, [Coin]]", "Removed: [~]" })
            CHECK_FALSE(storage.Load(YAML::Load(broken)));
        CHECK(storage.GetValues().Get(Str::Points, 0) == 2);
    }

    TEST_CASE("A part that breaks halfway starts empty") {
        EmptyStorage empty;
        ErrorLog errors;
        Storage& storage = Storage::Get(Lifetime::Playthrough);
        REQUIRE(storage.Load(YAML::Load("Parts: { StorageTests.Bag: { Gold: 12, Items: 7 } }")));
        CHECK(storage.GetPart<Bag>().Gold == 0);
        REQUIRE(errors.Errors.size() == 1);
        CHECK(errors.Errors[0].find("Items") != std::string::npos);
    }
}
