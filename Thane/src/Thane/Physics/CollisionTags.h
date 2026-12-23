#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace Thane {
    enum class CollisionAnswer { Ignore, Overlap, Block };

    class CollisionTags {
    public:
        static constexpr size_t MaxTags = 64;

        static constexpr char Solid[]   = "Solid";
        static constexpr char Body[]    = "Body";
        static constexpr char Trigger[] = "Trigger";

        CollisionTags();

        bool AddTag(const std::string& name);
        bool SetAnswer(const std::string& first, const std::string& second, CollisionAnswer answer);

        std::optional<uint32_t> Find(const std::string& name) const;
        std::optional<uint32_t> FindOrReport(const std::string& name, const std::string& user) const;
        const std::vector<std::string>& GetNames() const { return m_Names; }

        CollisionAnswer GetAnswer(uint32_t first, uint32_t second) const;

        static const CollisionTags& GetCurrent();
        static void Use(const CollisionTags& tags);

    private:
        std::vector<std::string> m_Names;

        std::array<uint64_t, MaxTags> m_Blocks {};
        std::array<uint64_t, MaxTags> m_Overlaps {};
    };
}
