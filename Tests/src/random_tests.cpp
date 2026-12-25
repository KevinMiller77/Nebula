#include <doctest/doctest.h>

#include <Utils/Random.h>

#include <cstdint>
#include <limits>

using namespace Thane;

TEST_SUITE("Random") {
    TEST_CASE("A seed gives the same numbers on every system") {
        RandomGenerator generator(0);

        CHECK(generator.UInt() == 0xE220A839u);
        CHECK(generator.UInt() == 0x6E789E6Au);
        CHECK(generator.UInt() == 0x06C45D18u);
    }

    TEST_CASE("A generator goes on where another one was") {
        RandomGenerator first(7);
        for (int i = 0; i < 1000; i++)
            first.UInt();

        RandomGenerator second(8);
        second.Seed(first.GetSeed(), first.GetUsedNumbers());

        for (int i = 0; i < 10; i++)
            CHECK(second.UInt() == first.UInt());
    }

    TEST_CASE("A count of any size is reached at once") {
        RandomGenerator generator(7);
        generator.Seed(7, std::numeric_limits<uint64_t>::max());

        generator.UInt();
        CHECK(generator.GetUsedNumbers() == 0);
    }

    TEST_CASE("Numbers are spread over the whole range") {
        RandomGenerator generator(7);
        int counts[10] = {};
        for (int i = 0; i < 100000; i++)
            counts[generator.Int(0, 9)]++;

        for (int count : counts) {
            CHECK(count > 9500);
            CHECK(count < 10500);
        }
    }
}
