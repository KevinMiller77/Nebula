#include <doctest/doctest.h>

#include <limits>

#include <yaml-cpp/yaml.h>

#include <Core/ThaneCommon.h>
#include <Storage/Variables.h>

#include "error_log.h"

using namespace Thane;

namespace {
    Str( Beaten  );
    Str( Points  );
    Str( Hours   );
    Str( Title   );
    Str( Offset  );
    Str( Place   );

    Str( Missing );
    Str( Laps    );

    Variables SaveAndLoad(const Variables& variables) {
        std::string text = YAML::Dump(variables.Save());
        Variables loaded = Variables::Load(YAML::Load(text));
        CHECK(YAML::Dump(loaded.Save()) == text);

        return loaded;
    }
}

TEST_SUITE("Variables") {
    TEST_CASE("Every kind of value is set, read, and the same after it was written down") {
        Variables made = { { Str::Beaten, true }, { Str::Points, 12 }, { Str::Hours, 6.5f }, { Str::Title, "Lost Lake" } };
        made.Set(Str::Offset, Vec2f(1.0f, -2.5f));
        made.Set(Str::Place, Vec3f(1.0f, 2.0f, 3.0f));

        for (const Variables& variables : { made, SaveAndLoad(made) }) {
            CHECK(variables.Get(Str::Beaten, false));
            CHECK(variables.Get(Str::Points, 0) == 12);
            CHECK(variables.Get(Str::Hours, 0.0f) == 6.5f);
            CHECK(variables.Get(Str::Title, "") == "Lost Lake");
            CHECK(variables.Get(Str::Offset, Vec2f()) == Vec2f(1.0f, -2.5f));
            CHECK(variables.Get(Str::Place, Vec3f()) == Vec3f(1.0f, 2.0f, 3.0f));
        }
    }

    TEST_CASE("A value that was never set gives the fallback, without a word") {
        ErrorLog log;
        Variables variables;
        CHECK(variables.Get(Str::Missing, 5) == 5);
        CHECK(variables.Get(Str::Missing, "none") == "none");
        CHECK_FALSE(variables.Has(Str::Missing));
        CHECK(log.Errors.empty());
    }

    TEST_CASE("Another kind than was set gives the fallback, and one error") {
        Variables variables = { { Str::Laps, "three" } };

        ErrorLog log;
        CHECK(variables.Get(Str::Laps, 1) == 1);
        CHECK(variables.Get(Str::Laps, 1) == 1);
        CHECK(log.Errors.size() == 1);
    }

    TEST_CASE("A whole number is fine where a number is asked for") {
        ErrorLog log;
        Variables variables = { { Str::Points, 12 } };
        CHECK(variables.Get(Str::Points, 0.0f) == 12.0f);
        CHECK(log.Errors.empty());
    }

    TEST_CASE("A value can be replaced by another kind, and removed") {
        Variables variables = { { Str::Points, 12 } };
        variables.Set(Str::Points, "many");
        CHECK(variables.Get(Str::Points, "") == "many");

        variables.Remove(Str::Points);
        CHECK(variables.IsEmpty());
    }

    TEST_CASE("Texts and numbers that look like something else keep their kind") {
        for (const char* text : { "12", "true", "no", "1.5", "", "~", "null", "[1, 2]", "a: b", "# x", " x ", "two\nlines", "Gr\xC3\xBC\xC3\x9F" "e", ".inf" }) {
            CAPTURE(text);
            CHECK(SaveAndLoad({ { Str::Title, text } }).Get(Str::Title, "fallback") == text);
        }

        for (float number : { 3.0f, -3.0f, 0.1f, 1e20f, 1e-20f, 16777216.0f, std::numeric_limits<float>::infinity() }) {
            CAPTURE(number);
            CHECK(SaveAndLoad({ { Str::Hours, number } }).Get(Str::Hours, 0.0f) == number);
        }
    }

    TEST_CASE("A number too small to read back is saved as zero") {
        float tiny = std::numeric_limits<float>::min() / 2.0f;
        Variables loaded = SaveAndLoad({ { Str::Hours, tiny }, { Str::Offset, Vec2f(-tiny, tiny) }, { Str::Place, Vec3f(tiny, tiny, tiny) } });
        CHECK(loaded.Get(Str::Hours, 5.0f) == 0.0f);
        CHECK(loaded.Get(Str::Offset, Vec2f(1.0f, 1.0f)) == Vec2f(0.0f, 0.0f));
        CHECK(loaded.Get(Str::Place, Vec3f(1.0f, 1.0f, 1.0f)) == Vec3f(0.0f, 0.0f, 0.0f));

        float smallest = std::numeric_limits<float>::min();
        CHECK(SaveAndLoad({ { Str::Hours, smallest } }).Get(Str::Hours, 0.0f) == smallest);
    }

    TEST_CASE("A broken value is left out, and the others load") {
        ErrorLog log;
        Variables loaded = Variables::Load(YAML::Load("{Points: 12, Offset: [1, a], Place: [1], Title: {a: b}, Hours: ~}"));
        CHECK(loaded.Get(Str::Points, 0) == 12);
        CHECK_FALSE(loaded.Has(Str::Offset));

        CHECK(Variables::Load(YAML::Load("~")).IsEmpty());
        CHECK(Variables::Load(YAML::Load("[1, 2]")).IsEmpty());
        CHECK(log.Errors.size() == 5);
        CHECK(Variables::Load(YAML::Load("Title: \"12\"")).Get(Str::Title, "") == "12");
    }
}
