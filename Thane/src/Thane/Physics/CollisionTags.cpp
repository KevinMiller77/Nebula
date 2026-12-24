#include "CollisionTags.h"

#include <algorithm>

#include <Core/ThaneCommon.h>
#include <Utils/Logging.h>
#include <Utils/StringOps.h>

namespace Thane {
    LogStr( Table, "The tag table" );

    static CollisionTags& Current() {
        static CollisionTags s_Tags;
        return s_Tags;
    }

    static void SetBit(uint64_t& bits, uint32_t index, bool on) {
        uint64_t bit = uint64_t(1) << index;
        bits = on ? bits | bit : bits & ~bit;
    }

    CollisionTags::CollisionTags()
        : m_Names { Solid, Body, Trigger }
    {
        SetAnswer(Solid, Solid, CollisionAnswer::Block);
        SetAnswer(Solid, Body, CollisionAnswer::Block);
        SetAnswer(Body, Body, CollisionAnswer::Block);
        SetAnswer(Body, Trigger, CollisionAnswer::Overlap);
    }

    bool CollisionTags::AddTag(const std::string& name) {
        if (Find(name))
            return true;

        if (name.empty() || m_Names.size() == MaxTags) {
            LOG_ERR("[Physics] The collision tag \"%s\" isn't added. A project has at most %zu, and each needs a name\n", name.c_str(), MaxTags);
            return false;
        }

        m_Names.push_back(name);

        return true;
    }

    bool CollisionTags::SetAnswer(const std::string& first, const std::string& second, CollisionAnswer answer) {
        std::optional<uint32_t> a = FindOrReport(first, LogStr::Table);
        std::optional<uint32_t> b = FindOrReport(second, LogStr::Table);
        if (!a || !b)
            return false;

        SetBit(m_Blocks[*a], *b, answer == CollisionAnswer::Block);
        SetBit(m_Blocks[*b], *a, answer == CollisionAnswer::Block);

        SetBit(m_Overlaps[*a], *b, answer == CollisionAnswer::Overlap);
        SetBit(m_Overlaps[*b], *a, answer == CollisionAnswer::Overlap);

        return true;
    }

    std::optional<uint32_t> CollisionTags::Find(const std::string& name) const {
        auto found = std::find(m_Names.begin(), m_Names.end(), name);
        if (found == m_Names.end())
            return std::nullopt;

        return (uint32_t)(found - m_Names.begin());
    }

    std::optional<uint32_t> CollisionTags::FindOrReport(const std::string& name, const std::string& user) const {
        std::optional<uint32_t> found = Find(name);
        if (!found)
            LOG_ERR("[Physics] %s uses the collision tag \"%s\", which the project doesn't have. Did you mean \"%s\"?\n", user.c_str(), name.c_str(), FindClosest(name, m_Names).c_str());

        return found;
    }

    CollisionAnswer CollisionTags::GetAnswer(uint32_t first, uint32_t second) const {
        if (m_Blocks[first] >> second & 1)
            return CollisionAnswer::Block;

        return m_Overlaps[first] >> second & 1 ? CollisionAnswer::Overlap : CollisionAnswer::Ignore;
    }

    const CollisionTags& CollisionTags::GetCurrent() {
        return Current();
    }

    void CollisionTags::Use(const CollisionTags& tags) {
        Current() = tags;
    }
}
