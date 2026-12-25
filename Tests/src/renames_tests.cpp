#include <doctest/doctest.h>

#include <string>
#include <vector>

#include <Storage/FieldsYAML.h>
#include <Storage/Renames.h>

#include "error_log.h"
#include "warning_log.h"

using namespace Thane;

namespace Forge {
    enum class Heat { Cold, Glowing };

    struct Oven {
        Heat State = Heat::Cold;
        int Coal = 1;
        int Hidden = 0;

        Unsaved( Hidden );
    };

    class Anvil {
    public:
        int GetHits() const { return m_Hits; }

    private:
        int m_Hits = 0;

        Fields( m_Hits );
    };

    enum class Metal { Iron, Gold };

    struct Ring {
        int Size = 1;
        int Weight = 2;
        int Shine = 0;

        Unsaved( Shine );
    };
}

TEST_SUITE("Renames") {
    TEST_CASE("Old saves find renamed values and fields") {
        WarningLog warnings;
        RenamedValue("Red", Forge::Heat::Glowing);
        RenamedField<Forge::Oven>("Fuel", "Coal");
        RenamedField<Forge::Anvil>("Blows", "Hits");

        Forge::Oven oven;
        LoadValue(YAML::Load("{ State: Red, Fuel: 8 }"), oven);
        CHECK(oven.State == Forge::Heat::Glowing);
        CHECK(oven.Coal == 8);

        Forge::Anvil anvil;
        LoadValue(YAML::Load("{ Blows: 4 }"), anvil);
        CHECK(anvil.GetHits() == 4);

        CHECK(SaveValue(oven)["State"].Scalar() == "Glowing");
        CHECK_FALSE(SaveValue(oven)["Fuel"]);
        CHECK(warnings.Warnings.empty());
    }

    TEST_CASE("A private field can be written as in the code") {
        RenamedField<Forge::Anvil>("m_Knocks", "m_Hits");
        Forge::Anvil anvil;
        LoadValue(YAML::Load("{ Knocks: 6 }"), anvil);
        CHECK(anvil.GetHits() == 6);
    }

    TEST_CASE("Several old names can mean the same field, and the new name still works") {
        RenamedField<Forge::Oven>("Fuel", "Coal");
        RenamedField<Forge::Oven>("Wood", "Coal");

        for (const char* name : { "Fuel", "Wood", "Coal" }) {
            Forge::Oven oven;
            LoadValue(YAML::Load("{ " + std::string(name) + ": 8 }"), oven);
            CHECK(oven.Coal == 8);
        }
    }

    TEST_CASE("With both names, the old one counts") {
        RenamedField<Forge::Oven>("Fuel", "Coal");
        Forge::Oven oven;
        LoadValue(YAML::Load("{ Coal: 1, Fuel: 8 }"), oven);
        CHECK(oven.Coal == 8);
    }

    TEST_CASE("A rename that can't be right is an error and changes nothing") {
        ErrorLog errors;
        RenamedValue("Iron", Forge::Metal::Gold);
        RenamedField<Forge::Ring>("Size", "Weight");
        RenamedField<Forge::Ring>("Girth", "Sise");
        RenamedField<Forge::Ring>("Girth", "Shine");
        CHECK(errors.Errors.size() == 4);

        Forge::Metal metal = Forge::Metal::Gold;
        LoadValue(YAML::Load("Iron"), metal);
        CHECK(metal == Forge::Metal::Iron);

        Forge::Ring ring;
        LoadValue(YAML::Load("{ Size: 5 }"), ring);
        CHECK(ring.Size == 5);
        CHECK(ring.Weight == 2);
    }
}
