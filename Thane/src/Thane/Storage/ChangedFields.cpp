#include "ChangedFields.h"

#include <algorithm>
#include <string>

namespace Thane {
    static constexpr char s_GoneTag[] = "!Gone";

    static YAML::Node MarkAsGone() {
        YAML::Node gone("");
        gone.SetTag(s_GoneTag);

        return gone;
    }

    static bool IsGone(const YAML::Node& field) {
        return field.Tag() == s_GoneTag;
    }

    static bool HasNamedFields(const YAML::Node& node) {
        return node.IsMap() && std::all_of(node.begin(), node.end(), [](const auto& field) { return field.first.IsScalar(); });
    }

    static bool AreEqual(const YAML::Node& one, const YAML::Node& other) {
        return YAML::Dump(one) == YAML::Dump(other);
    }

    // What isn't a map of names counts as one field
    std::optional<YAML::Node> FindChangedFields(const YAML::Node& before, const YAML::Node& now) {
        if (AreEqual(before, now))
            return std::nullopt;

        if (!HasNamedFields(before) || !(HasNamedFields(now) || now.IsNull()))
            return YAML::Clone(now);

        YAML::Node changes(YAML::NodeType::Map);
        for (const auto& field : now) {
            std::string name = field.first.Scalar();
            if (!before[name] || !AreEqual(before[name], field.second))
                changes[name] = YAML::Clone(field.second);
        }

        for (const auto& field : before) {
            std::string name = field.first.Scalar();
            if (now.IsNull() || !now[name])
                changes[name] = MarkAsGone();
        }

        return changes.size() > 0 ? std::optional<YAML::Node>(changes) : std::nullopt;
    }

    YAML::Node ApplyChangedFields(const YAML::Node& before, const YAML::Node& changes) {
        if (!HasNamedFields(before) || !HasNamedFields(changes))
            return YAML::Clone(changes);

        YAML::Node now = YAML::Clone(before);
        for (const auto& field : changes) {
            std::string name = field.first.Scalar();
            if (IsGone(field.second))
                now.remove(name);
            else
                now[name] = YAML::Clone(field.second);
        }

        return now;
    }

    bool HasMissingField(const YAML::Node& changes) {
        return changes.IsMap() && std::any_of(changes.begin(), changes.end(), [](const auto& field) { return IsGone(field.second); });
    }
}
