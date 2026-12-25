#pragma once

#include <optional>

#include <yaml-cpp/yaml.h>

namespace Thane {
    std::optional<YAML::Node> FindChangedFields(const YAML::Node& before, const YAML::Node& now);
    YAML::Node ApplyChangedFields(const YAML::Node& before, const YAML::Node& changes);

    bool HasMissingField(const YAML::Node& changes);
}
