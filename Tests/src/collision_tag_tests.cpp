#include <doctest/doctest.h>

#include <Physics/CollisionTags.h>

using namespace Thane;

namespace {
    const std::string s_Water = "Water";
    const std::string s_Ghost = "Ghost";

    CollisionAnswer Answer(const CollisionTags& tags, const std::string& first, const std::string& second) {
        CollisionAnswer answer = tags.GetAnswer(*tags.Find(first), *tags.Find(second));
        CHECK(tags.GetAnswer(*tags.Find(second), *tags.Find(first)) == answer);

        return answer;
    }
}

TEST_SUITE("CollisionTags") {
    TEST_CASE("The built-in tags block walls and notice bodies") {
        CollisionTags tags;
        CHECK(Answer(tags, CollisionTags::Solid, CollisionTags::Body) == CollisionAnswer::Block);
        CHECK(Answer(tags, CollisionTags::Body, CollisionTags::Body) == CollisionAnswer::Block);
        CHECK(Answer(tags, CollisionTags::Trigger, CollisionTags::Body) == CollisionAnswer::Overlap);
        CHECK(Answer(tags, CollisionTags::Trigger, CollisionTags::Solid) == CollisionAnswer::Ignore);
        CHECK(Answer(tags, CollisionTags::Trigger, CollisionTags::Trigger) == CollisionAnswer::Ignore);
    }

    TEST_CASE("A project's own tag ignores everything until it is told otherwise") {
        CollisionTags tags;
        REQUIRE(tags.AddTag(s_Water));
        for (const std::string& name : tags.GetNames())
            CHECK(Answer(tags, s_Water, name) == CollisionAnswer::Ignore);

        CHECK(tags.SetAnswer(s_Water, CollisionTags::Body, CollisionAnswer::Block));
        CHECK(Answer(tags, s_Water, CollisionTags::Body) == CollisionAnswer::Block);
        CHECK(Answer(tags, s_Water, CollisionTags::Solid) == CollisionAnswer::Ignore);
    }

    TEST_CASE("An answer replaces the one before, also for built-in tags") {
        CollisionTags tags;
        tags.SetAnswer(CollisionTags::Body, CollisionTags::Body, CollisionAnswer::Overlap);
        CHECK(Answer(tags, CollisionTags::Body, CollisionTags::Body) == CollisionAnswer::Overlap);

        tags.SetAnswer(CollisionTags::Body, CollisionTags::Body, CollisionAnswer::Ignore);
        CHECK(Answer(tags, CollisionTags::Body, CollisionTags::Body) == CollisionAnswer::Ignore);
        CHECK(Answer(tags, CollisionTags::Body, CollisionTags::Solid) == CollisionAnswer::Block);
    }

    TEST_CASE("Unknown tags are refused, and adding one twice is fine") {
        CollisionTags tags;
        CHECK_FALSE(tags.SetAnswer(s_Ghost, CollisionTags::Body, CollisionAnswer::Block));

        CHECK(tags.AddTag(s_Ghost));
        CHECK(tags.AddTag(s_Ghost));
        CHECK(tags.GetNames().size() == 4);
        CHECK_FALSE(tags.AddTag(""));
    }

    TEST_CASE("The last of 64 tags works like the first, and there is no room for more") {
        CollisionTags tags;
        while (tags.GetNames().size() < CollisionTags::MaxTags)
            REQUIRE(tags.AddTag(s_Ghost + std::to_string(tags.GetNames().size())));

        const std::string& last = tags.GetNames().back();
        CHECK(tags.SetAnswer(last, last, CollisionAnswer::Overlap));
        CHECK(tags.SetAnswer(last, CollisionTags::Solid, CollisionAnswer::Block));
        CHECK(Answer(tags, last, last) == CollisionAnswer::Overlap);
        CHECK(Answer(tags, last, CollisionTags::Solid) == CollisionAnswer::Block);

        CHECK_FALSE(tags.AddTag(s_Water));
    }
}
