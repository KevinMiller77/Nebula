#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>

namespace Thane {
    class SHA256 {
    public:
        using Digest = std::array<uint8_t, 32>;

        void Add(const void* data, size_t size);
        void Add(const std::string& text) { Add(text.data(), text.size()); }

        // Call once, after the last Add
        Digest Finish();

        static Digest Of(const std::string& text);
        static std::string ToHex(const Digest& digest);

    private:
        void AddBlock(const uint8_t* block);

        std::array<uint32_t, 8> m_State = {
            0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a, 0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19
        };

        std::array<uint8_t, 64> m_Block = {};
        size_t m_BlockSize = 0;
        uint64_t m_TotalSize = 0;
    };
}
