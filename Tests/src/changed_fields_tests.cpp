#include <doctest/doctest.h>

#include <string>

#include <Storage/ChangedFields.h>

using namespace Thane;

TEST_SUITE("ChangedFields") {
    TEST_CASE("Only fields that are different are changes, and they lead from one to the other") {
        struct Example {
            std::string Before;
            std::string Now;
            std::string Changes;
        };

        const Example examples[] = {
            { "{A: 1, B: 2}", "{A: 1, B: 3}", "{B: 3}" },
            { "{A: 1}", "{A: 1, B: 2}", "{B: 2}" },
            { "{A: 1, B: 2}", "{A: 1}", "{B: !Gone \"\"}" },
            { "{A: 1}", "~", "{A: !Gone \"\"}" },
            { "{A: {X: 1, Y: 2}}", "{A: {X: 1, Y: 3}}", "{A: {X: 1, Y: 3}}" },
            { "[1, 2]", "[1, 3]", "[1, 3]" },
            { "~", "{A: 1}", "{A: 1}" },
            { "{A: 1}", "[1]", "[1]" },
            { "[1]", "{A: 1}", "{A: 1}" },
            { "{A: 1, B: 2}", "{A: ~, B: 2}", "{A: ~}" },
            { "{[1, 2]: 3}", "{[1, 2]: 4}", "{[1, 2]: 4}" },
            { "{A: 1}", "{[1, 2]: 4}", "{[1, 2]: 4}" },
            { "{[1, 2]: 4}", "{A: 1}", "{A: 1}" }
        };

        for (const Example& example : examples) {
            CAPTURE(example.Before);
            CAPTURE(example.Now);
            const YAML::Node before = YAML::Load(example.Before), now = YAML::Load(example.Now);
            std::optional<YAML::Node> changes = FindChangedFields(before, now);
            REQUIRE(changes);
            changes->SetStyle(YAML::EmitterStyle::Flow);
            CHECK(YAML::Dump(*changes) == YAML::Dump(YAML::Load(example.Changes)));

            const YAML::Node applied = ApplyChangedFields(before, YAML::Load(YAML::Dump(*changes)));
            if (now.IsNull())
                CHECK(applied.size() == 0);
            else
                CHECK(YAML::Dump(applied) == YAML::Dump(now));

            CHECK_FALSE(FindChangedFields(now, now));
            CHECK(YAML::Dump(before) == YAML::Dump(YAML::Load(example.Before)));
        }
    }

    TEST_CASE("Another order, or empty and nothing, is no change") {
        CHECK_FALSE(FindChangedFields(YAML::Load("{A: 1, B: 2}"), YAML::Load("{B: 2, A: 1}")));
        CHECK_FALSE(FindChangedFields(YAML::Load("{}"), YAML::Load("~")));
    }

    TEST_CASE("Changes and their result are copies") {
        const YAML::Node before = YAML::Load("{A: {X: 1}, B: {X: 1}}"), now = YAML::Load("{A: {X: 1}, B: {X: 2}}");
        YAML::Node changes = *FindChangedFields(before, now);
        YAML::Node applied = ApplyChangedFields(before, changes);

        changes["B"]["X"] = 5;
        CHECK(now["B"]["X"].as<int>() == 2);
        CHECK(applied["B"]["X"].as<int>() == 2);

        applied["A"]["X"] = 6;
        CHECK(before["A"]["X"].as<int>() == 1);

        const YAML::Node oldList = YAML::Load("[1]"), list = YAML::Load("[2]");
        YAML::Node whole = *FindChangedFields(oldList, list);
        YAML::Node appliedWhole = ApplyChangedFields(oldList, whole);
        whole[0] = 5;
        CHECK(list[0].as<int>() == 2);
        CHECK(appliedWhole[0].as<int>() == 2);
    }

    TEST_CASE("A field that is gone is noticed") {
        CHECK(HasMissingField(YAML::Load("{A: 1, B: !Gone ''}")));
        CHECK_FALSE(HasMissingField(YAML::Load("{A: 1, B: ~}")));
        CHECK_FALSE(HasMissingField(YAML::Load("{A: 1}")));
        CHECK_FALSE(HasMissingField(YAML::Load("[~]")));
    }
}
