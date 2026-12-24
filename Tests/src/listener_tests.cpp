#include <doctest/doctest.h>

#include <thread>

#include <Thane.h>

using namespace Thane;

namespace {
    struct Rang {
        int Times = 1;
    };

    struct Answered {};

    int CountErrors(const std::function<void()>& run) {
        int errors = 0;
        uint32_t sink = Log::AddSink([&](LogLevel level, const char*) { errors += level == LogLevel::Error; }, false);
        run();
        Log::RemoveSink(sink);

        return errors;
    }
}

TEST_SUITE("Listeners") {
    TEST_CASE("Everyone hears an event at once, in the order they started") {
        std::string heard;
        Listener first = Events::Listen<Rang>([&](const Rang& rang) { heard += "a" + std::to_string(rang.Times); });
        Listener second = Events::Listen<Rang>([&](const Rang& rang) { heard += "b" + std::to_string(rang.Times); });

        Events::Send(Rang { 3 });
        CHECK(heard == "a3b3");

        Events::Send(Answered());
        CHECK(heard == "a3b3");
    }

    TEST_CASE("A listener hears until it stops, is destroyed or is replaced") {
        int heard = 0;
        auto count = [&](const Rang&) { heard++; };

        {
            Listener listener = Events::Listen<Rang>(count);
            Listener moved = std::move(listener);
            CHECK_FALSE(listener.IsListening());
            CHECK(moved.IsListening());

            moved = Events::Listen<Rang>(count);
            Events::Send(Rang());
            CHECK(heard == 1);
        }

        Listener stopped = Events::Listen<Rang>(count);
        stopped.Stop();
        stopped.Stop();

        Events::Send(Rang());
        CHECK(heard == 1);
    }

    TEST_CASE("A listener can stop itself or another while hearing") {
        std::string heard;
        Listener first, second, third;

        first = Events::Listen<Rang>([&, kept = std::string("a")](const Rang&) {
            first.Stop();
            second.Stop();
            heard += kept;
        });
        second = Events::Listen<Rang>([&](const Rang&) { heard += "b"; });
        third = Events::Listen<Rang>([&](const Rang&) { heard += "c"; });

        Events::Send(Rang());
        CHECK(heard == "ac");
    }

    TEST_CASE("A listener started while hearing hears the next event") {
        int heard = 0;
        Listener late;
        Listener starter = Events::Listen<Rang>([&](const Rang&) {
            if (!late.IsListening())
                late = Events::Listen<Rang>([&](const Rang&) { heard++; });
        });

        Events::Send(Rang());
        CHECK(heard == 0);

        Events::Send(Rang());
        CHECK(heard == 1);
    }

    TEST_CASE("An event sent while hearing another is heard first") {
        std::string heard;
        Listener answers = Events::Listen<Rang>([&](const Rang&) { Events::Send(Answered()); });
        Listener rang = Events::Listen<Rang>([&](const Rang&) { heard += "rang"; });
        Listener answered = Events::Listen<Answered>([&](const Answered&) { heard += "answered "; });

        Events::Send(Rang());
        CHECK(heard == "answered rang");
    }

    TEST_CASE("Events that send each other in a circle stop with one error") {
        int heard = 0;
        auto answer = [&](const Rang&) { heard++; Events::Send(Answered()); };
        Listener first = Events::Listen<Rang>(answer);
        Listener second = Events::Listen<Rang>(answer);
        Listener ring = Events::Listen<Answered>([](const Answered&) { Events::Send(Rang()); });

        CHECK(CountErrors([] { Events::Send(Rang()); }) == 1);
        CHECK(heard == 32);

        ring.Stop();
        Events::Send(Rang());
        CHECK(heard == 34);
    }

    TEST_CASE("Another thread can't send or listen") {
        int heard = 0;
        Listener listener = Events::Listen<Rang>([&](const Rang&) { heard++; });

        int errors = CountErrors([] {
            std::thread([] {
                Events::Send(Rang());
                CHECK_FALSE(Events::Listen<Rang>([](const Rang&) {}).IsListening());
            }).join();
        });

        CHECK(errors == 2);
        CHECK(heard == 0);
    }
}
