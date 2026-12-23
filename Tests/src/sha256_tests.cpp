#include <doctest/doctest.h>

#include <string>

#include <Utils/SHA256.h>

using Thane::SHA256;

namespace {
    std::string HexOf(const std::string& text) {
        return SHA256::ToHex(SHA256::Of(text));
    }
}

TEST_SUITE("SHA256") {
    TEST_CASE("Published answers") {
        CHECK(HexOf("") == "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855");
        CHECK(HexOf("abc") == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
    }

    TEST_CASE("Sizes around a block edge") {
        CHECK(HexOf(std::string(55, 'a')) == "9f4390f8d30c2dd92ec9f095b65e2b9ae9b0a925a5258e241c9f1e910f734318");
        CHECK(HexOf(std::string(56, 'a')) == "b35439a4ac6f0948b6d6f9e3c6af0f5f590ce20f1bde7090ef7970686ec6738a");
        CHECK(HexOf(std::string(64, 'a')) == "ffe054fe7ae0cb6dc65c3af9b61d5209f439851db43d0ba5997337df154668eb");
    }

    TEST_CASE("Adding in pieces") {
        SHA256 hash;
        for (int i = 0; i < 1000; i++)
            hash.Add("a");

        CHECK(hash.Finish() == SHA256::Of(std::string(1000, 'a')));
    }
}
