#include <doctest/doctest.h>

#include <Utils/TypeName.h>

using namespace Thane;

namespace Smithy {
    struct Sword {};
    enum class Metal { Iron };
    class Anvil {};
}

TEST_SUITE("Type names") {
    TEST_CASE("The name of a type has its namespace, with dots") {
        CHECK(GetTypeName<Smithy::Sword>() == "Smithy.Sword");
        CHECK(GetTypeName<Smithy::Metal>() == "Smithy.Metal");
        CHECK(GetTypeName<Smithy::Anvil>() == "Smithy.Anvil");
        CHECK(GetTypeName<int>() == "int");
    }
}
