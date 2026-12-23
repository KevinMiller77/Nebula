#include <doctest/doctest.h>

#include <Animation/AnimSequence.h>

using namespace Thane;

TEST_SUITE("AnimSequence") {
    TEST_CASE("Frames are held for whole ticks") {
        Flipbook book;
        CHECK(book.GetFrameIndexAt(4, true) == 0);

        book.AddFrame(Ref<Texture2D>());
        book.AddFrame(Ref<Texture2D>(), 2);

        CHECK(book.GetFrameIndexAt(0, true) == 0);
        CHECK(book.GetFrameIndexAt(2, true) == 1);
        CHECK(book.GetFrameIndexAt(3, true) == 0);
        CHECK(book.GetFrameIndexAt(-1, true) == 1);
        CHECK(book.GetFrameIndexAt(9, false) == 1);
    }

    TEST_CASE("The sequence sets the speed of its flipbooks") {
        Ref<Flipbook> book = CreateRef<Flipbook>();
        book->AddFrame(Ref<Texture2D>());
        book->AddFrame(Ref<Texture2D>(), 3);

        AnimSequence sequence("Walk");
        sequence.SetFlipbook(book);
        sequence.SetFramesPerSecond(8.0f);

        CHECK(sequence.GetLength(0.0f) == doctest::Approx(0.5f));
        CHECK(sequence.GetTickAt(0.25f) == 2);
    }
}
