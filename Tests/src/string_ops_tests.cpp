#include <doctest/doctest.h>

#include <Utils/StringOps.h>

using namespace Thane;

TEST_SUITE("StringOps") {
    TEST_CASE("Only the capital letters of a text change to lowercase") {
        CHECK(ToLowercase("LeftStick 2.PNG") == "leftstick 2.png");
        CHECK(ToLowercase("B\u00c4ume") == "b\u00c4ume");
        CHECK(ToLowercase("").empty());
    }
}
