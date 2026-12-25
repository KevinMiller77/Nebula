#include <doctest/doctest.h>

#include <random>
#include <set>

#include <Utils/UsedNames.h>

using namespace Thane;

namespace {
    constexpr char Fallback[] = "Thing";

    std::string Name(const std::string& wanted, const std::vector<std::string>& others) {
        UsedNames used;
        for (const std::string& other : others)
            used.Add(other);

        return used.FindFree(wanted, Fallback);
    }
}

TEST_SUITE("UsedNames") {
    TEST_CASE("A free name stays as it is") {
        CHECK(Name("Tree", {}) == "Tree");
        CHECK(Name("Tree", { "Treehouse", "tree", "Tree1" }) == "Tree");
        CHECK(Name("Tree7", { "Tree" }) == "Tree7");
    }

    TEST_CASE("A taken name gets the next free number") {
        CHECK(Name("Tree", { "Tree" }) == "Tree1");
        CHECK(Name("Tree", { "Tree", "Tree1", "Tree2" }) == "Tree3");
        CHECK(Name("Tree", { "Tree10", "Tree2", "Tree", "Tree1" }) == "Tree3");
    }

    TEST_CASE("A copy of a numbered thing counts on, instead of getting a second number") {
        CHECK(Name("Tree1", { "Tree", "Tree1" }) == "Tree2");
        CHECK(Name("Tree9", { "Tree9" }) == "Tree10");
    }

    TEST_CASE("Something without a name gets one") {
        CHECK(Name("", {}) == "Thing");
        CHECK(Name("", { "Thing" }) == "Thing1");
    }

    TEST_CASE("A name that is no longer used is free again") {
        UsedNames used;
        for (const char* name : { "Tree", "Tree1", "Tree2", "Tree3", "Tree4" })
            used.Add(name);

        used.Remove("Tree2");
        used.Remove("Tree2");
        used.Remove("Bush7");
        CHECK(used.FindFree("Tree", Fallback) == "Tree2");
        CHECK(used.FindFree("Tree2", Fallback) == "Tree2");
        CHECK(used.FindFree("Tree3", Fallback) == "Tree5");

        used.Remove("Tree4");
        used.Add("Tree2");
        CHECK(used.FindFree("Tree", Fallback) == "Tree4");

        used.Remove("Tree");
        CHECK(used.FindFree("Tree", Fallback) == "Tree");
    }

    TEST_CASE("Any order of adding and removing finds the first free number") {
        UsedNames used;
        std::set<uint32_t> numbers;
        used.Add("Tree");

        std::mt19937 random(7);
        for (int i = 0; i < 2000; i++) {
            uint32_t number = 1 + random() % 40;
            std::string name = "Tree" + std::to_string(number);
            if (numbers.insert(number).second) {
                used.Add(name);
            } else {
                numbers.erase(number);
                used.Remove(name);
            }

            uint32_t free = 1;
            while (numbers.count(free) > 0)
                free++;
            REQUIRE(used.FindFree("Tree", Fallback) == "Tree" + std::to_string(free));
        }
    }

    TEST_CASE("Unusual numbers are part of the name") {
        CHECK(Name("7", { "7" }) == "71");
        CHECK(Name("7", { "7", "71" }) == "72");
        CHECK(Name("Card999999999", { "Card999999999", "Card1000000000" }) == "Card1000000001");
        CHECK(Name("Room007", { "Room007" }) == "Room008");
        CHECK(Name("Card12345678901", { "Card12345678901" }) == "Card12345678902");
    }
}
