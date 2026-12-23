#include <doctest/doctest.h>

#include <Utils/UniqueName.h>

using namespace Thane;

namespace {
    struct Thing {
        std::string Name;
    };

    constexpr char Fallback[] = "Thing";

    std::string Name(const std::string& wanted, const std::vector<Thing>& others) {
        return GetUniqueName(wanted, Fallback, others);
    }
}

TEST_SUITE("UniqueName") {
    TEST_CASE("A free name stays as it is") {
        CHECK(Name("Tree", {}) == "Tree");
        CHECK(Name("Tree", { { "Treehouse" }, { "tree" }, { "Tree1" } }) == "Tree");
        CHECK(Name("Tree7", { { "Tree" } }) == "Tree7");
    }

    TEST_CASE("A taken name gets the next free number") {
        CHECK(Name("Tree", { { "Tree" } }) == "Tree1");
        CHECK(Name("Tree", { { "Tree" }, { "Tree1" }, { "Tree2" } }) == "Tree3");
        CHECK(Name("Tree", { { "Tree10" }, { "Tree2" }, { "Tree" }, { "Tree1" } }) == "Tree3");
    }

    TEST_CASE("A copy of a numbered thing counts on, instead of getting a second number") {
        CHECK(Name("Tree1", { { "Tree" }, { "Tree1" } }) == "Tree2");
        CHECK(Name("Tree9", { { "Tree9" } }) == "Tree10");
    }

    TEST_CASE("Something without a name gets one") {
        CHECK(Name("", {}) == "Thing");
        CHECK(Name("", { { "Thing" } }) == "Thing1");
    }

    TEST_CASE("Unusual numbers are part of the name") {
        CHECK(Name("7", { { "7" } }) == "71");
        CHECK(Name("Room007", { { "Room007" } }) == "Room008");
        CHECK(Name("Card12345678901", { { "Card12345678901" } }) == "Card12345678902");
    }
}
