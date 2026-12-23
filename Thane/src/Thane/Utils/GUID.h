#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>

namespace Thane {
    // 128 bits, written like 7f3c9a1e-5b2d-4c11-9e0a-3d6f2b8c4a71
    class GUID {
    public:
        GUID() = default;

        static GUID Generate();
        // The same on every run. The scope keeps equal names apart, such as a sprite and a texture
        static GUID FromName(const std::string& scope, const std::string& name);
        // Invalid if the text isn't a GUID
        static GUID FromString(const std::string& text);

        std::string ToString() const;
        bool IsValid() const { return m_High != 0 || m_Low != 0; }

        bool operator==(const GUID& other) const { return m_High == other.m_High && m_Low == other.m_Low; }
        bool operator!=(const GUID& other) const { return !(*this == other); }
        bool operator<(const GUID& other) const { return m_High != other.m_High ? m_High < other.m_High : m_Low < other.m_Low; }

    private:
        GUID(uint64_t high, uint64_t low) : m_High(high), m_Low(low) {}

        uint64_t m_High = 0;
        uint64_t m_Low = 0;

        friend struct std::hash<GUID>;
    };
}

namespace std {
    template<>
    struct hash<Thane::GUID> {
        size_t operator()(const Thane::GUID& id) const { return (size_t)(id.m_High ^ id.m_Low); }
    };
}
