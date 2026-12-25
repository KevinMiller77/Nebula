#include <doctest/doctest.h>

#include <map>
#include <string>
#include <vector>

#include <Utils/Fields.h>

using namespace Thane;

namespace Smithy {
    struct Sword {
        std::string Label;
        int Damage = 1;
    };
}

namespace {
    struct Bag {
        int Gold = 0;
        bool IsShown = false;
        std::vector<Smithy::Sword> Swords;
        std::map<std::string, float> Prices;
        Smithy::Sword Best;
        int Weight = 0;
        float Größe = 1.0f;
        float Straße = 1.0f;

        Unsaved( IsShown, Weight );
    };

    class Chest {
    public:
        explicit Chest(int coins) : m_Coins(coins) {}

    protected:
        int m_Coins;

    private:
        std::string m_Owner = "Nobody";
        int m_Dust = 3;

        Fields( m_Coins, m_Owner );
    };

    class BigChest : public Chest {
    public:
        BigChest() : Chest(9) {}

    private:
        int m_Locks = 2;

        Fields( m_Coins, m_Locks );
    };

    struct Empty {};

    struct TwentyFour {
        int A, B, C, D, E, F, G, H, I, J, K, L, M, N, O, P, Q, R, S, T, U, V, W, X;
    };

    template<typename T>
    std::vector<std::string> GetSavedNames(T& object) {
        std::vector<std::string> names;
        VisitSavedFields(object, [&](std::string_view name, auto&) { names.push_back(std::string(name)); });

        return names;
    }
}

TEST_SUITE("Fields") {
    TEST_CASE("A plain struct tells the names of its fields in order") {
        Bag bag;
        CHECK(GetSavedNames(bag) == std::vector<std::string> { "Gold", "Swords", "Prices", "Best", "Größe", "Straße" });

        const Smithy::Sword sword;
        CHECK(GetSavedNames(sword) == std::vector<std::string> { "Label", "Damage" });
    }

    TEST_CASE("A class with private fields lists them, and m_ isn't part of the name") {
        const Chest chest(4);
        CHECK(GetSavedNames(chest) == std::vector<std::string> { "Coins", "Owner" });

        BigChest bigChest;
        CHECK(GetSavedNames(bigChest) == std::vector<std::string> { "Coins", "Locks" });
    }

    TEST_CASE("A struct can have no fields, or twenty four") {
        Empty empty;
        CHECK(GetSavedNames(empty).empty());

        TwentyFour twentyFour = {};
        std::vector<std::string> names = GetSavedNames(twentyFour);
        REQUIRE(names.size() == 24);
        CHECK(names.back() == "X");
    }

    TEST_CASE("A visit reaches the fields themselves") {
        auto setNumbers = [](std::string_view, auto& field) {
            if constexpr (std::is_assignable_v<decltype(field), int> && !std::is_class_v<std::remove_reference_t<decltype(field)>>)
                field = 7;
        };

        Smithy::Sword sword;
        VisitSavedFields(sword, setNumbers);
        CHECK(sword.Damage == 7);

        TwentyFour twentyFour = {};
        VisitSavedFields(twentyFour, setNumbers);
        CHECK(twentyFour.A == 7);
        CHECK(twentyFour.X == 7);
    }
}
