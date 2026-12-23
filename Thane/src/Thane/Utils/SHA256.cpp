#include "SHA256.h"

#include <algorithm>
#include <cstring>

namespace Thane {
    static constexpr char s_HexDigits[] = "0123456789abcdef";

    namespace {
        constexpr uint32_t s_RoundConstants[64] = {
            0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5,
            0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174,
            0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da,
            0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967,
            0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85,
            0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
            0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3,
            0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2
        };

        uint32_t RotateRight(uint32_t value, int bits) {
            return (value >> bits) | (value << (32 - bits));
        }
    }

    void SHA256::Add(const void* data, size_t size) {
        const uint8_t* bytes = (const uint8_t*)data;
        m_TotalSize += size;

        while (size > 0) {
            size_t count = std::min(size, m_Block.size() - m_BlockSize);
            std::memcpy(m_Block.data() + m_BlockSize, bytes, count);

            m_BlockSize += count;
            bytes += count;
            size -= count;

            if (m_BlockSize == m_Block.size()) {
                AddBlock(m_Block.data());
                m_BlockSize = 0;
            }
        }
    }

    SHA256::Digest SHA256::Finish() {
        uint64_t bitCount = m_TotalSize * 8;

        const uint8_t end = 0x80;
        const uint8_t zero = 0;
        Add(&end, 1);
        while (m_BlockSize != 56)
            Add(&zero, 1);

        uint8_t length[8];
        for (int i = 0; i < 8; i++)
            length[i] = (uint8_t)(bitCount >> (56 - 8 * i));
        Add(length, sizeof(length));

        Digest digest;
        for (size_t i = 0; i < digest.size(); i++)
            digest[i] = (uint8_t)(m_State[i / 4] >> (24 - 8 * (i % 4)));
        return digest;
    }

    void SHA256::AddBlock(const uint8_t* block) {
        uint32_t words[64];
        for (int i = 0; i < 16; i++) {
            const uint8_t* b = block + i * 4;
            words[i] = ((uint32_t)b[0] << 24) | ((uint32_t)b[1] << 16) | ((uint32_t)b[2] << 8) | b[3];
        }
        for (int i = 16; i < 64; i++) {
            uint32_t x = words[i - 15];
            uint32_t y = words[i - 2];
            uint32_t s0 = RotateRight(x, 7) ^ RotateRight(x, 18) ^ (x >> 3);
            uint32_t s1 = RotateRight(y, 17) ^ RotateRight(y, 19) ^ (y >> 10);
            words[i] = words[i - 16] + s0 + words[i - 7] + s1;
        }

        auto [a, b, c, d, e, f, g, h] = m_State;
        for (int i = 0; i < 64; i++) {
            uint32_t s1 = RotateRight(e, 6) ^ RotateRight(e, 11) ^ RotateRight(e, 25);
            uint32_t choice = (e & f) ^ (~e & g);
            uint32_t t1 = h + s1 + choice + s_RoundConstants[i] + words[i];

            uint32_t s0 = RotateRight(a, 2) ^ RotateRight(a, 13) ^ RotateRight(a, 22);
            uint32_t majority = (a & b) ^ (a & c) ^ (b & c);
            uint32_t t2 = s0 + majority;

            h = g;
            g = f;
            f = e;
            e = d + t1;
            d = c;
            c = b;
            b = a;
            a = t1 + t2;
        }

        const uint32_t result[8] = { a, b, c, d, e, f, g, h };
        for (int i = 0; i < 8; i++)
            m_State[i] += result[i];
    }

    SHA256::Digest SHA256::Of(const std::string& text) {
        SHA256 hash;
        hash.Add(text);
        return hash.Finish();
    }

    std::string SHA256::ToHex(const Digest& digest) {
        std::string text;
        for (uint8_t byte : digest) {
            text += s_HexDigits[byte >> 4];
            text += s_HexDigits[byte & 0xF];
        }
        return text;
    }
}
