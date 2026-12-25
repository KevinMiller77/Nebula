#pragma once

#include <string>

#include <yaml-cpp/yaml.h>

namespace Thane {
    inline bool IsMissing(const YAML::Node& saved) {
        return !saved || saved.IsNull();
    }

    inline std::string ReadText(const YAML::Node& saved) {
        return saved && saved.IsScalar() ? saved.as<std::string>() : "";
    }
}
