#include "GUID.h"

#include <cctype>
#include <random>

#include <Utils/SHA256.h>

namespace Thane {
    static constexpr char s_HexDigits[] = "0123456789abcdef";

    namespace {
        constexpr size_t TextLength = 36;

        bool IsDash(size_t index) {
            return index == 8 || index == 13 || index == 18 || index == 23;
        }

        uint64_t WithVersion(uint64_t high, uint64_t version) {
            return (high & ~0xF000ull) | (version << 12);
        }

        uint64_t WithVariant(uint64_t low) {
            return (low & ~(0xC0ull << 56)) | (0x80ull << 56);
        }
    }

    GUID GUID::Generate() {
        std::random_device random;
        auto next = [&random] { return ((uint64_t)random() << 32) | random(); };

        uint64_t high = next();
        uint64_t low = next();
        return GUID(WithVersion(high, 4), WithVariant(low));
    }

    GUID GUID::FromName(const std::string& scope, const std::string& name) {
        SHA256 hash;
        hash.Add(scope.c_str(), scope.size() + 1);
        hash.Add(name);
        SHA256::Digest digest = hash.Finish();

        uint64_t high = 0;
        uint64_t low = 0;
        for (int i = 0; i < 8; i++) {
            high = (high << 8) | digest[i];
            low = (low << 8) | digest[i + 8];
        }
        return GUID(WithVersion(high, 8), WithVariant(low));
    }

    GUID GUID::FromString(const std::string& text) {
        if (text.size() != TextLength)
            return GUID();

        uint64_t halves[2] = {};
        int digits = 0;

        for (size_t i = 0; i < TextLength; i++) {
            if (IsDash(i)) {
                if (text[i] != '-')
                    return GUID();
                continue;
            }

            unsigned char c = (unsigned char)text[i];
            if (!std::isxdigit(c))
                return GUID();

            uint64_t value = std::isdigit(c) ? c - '0' : std::tolower(c) - 'a' + 10;
            uint64_t& half = halves[digits / 16];
            half = (half << 4) | value;
            digits++;
        }

        return GUID(halves[0], halves[1]);
    }

    std::string GUID::ToString() const {
        std::string text;
        text.reserve(TextLength);

        int digits = 0;
        for (size_t i = 0; i < TextLength; i++) {
            if (IsDash(i)) {
                text += '-';
                continue;
            }

            uint64_t half = digits < 16 ? m_High : m_Low;
            text += s_HexDigits[(half >> (60 - 4 * (digits % 16))) & 0xF];
            digits++;
        }

        return text;
    }
}
