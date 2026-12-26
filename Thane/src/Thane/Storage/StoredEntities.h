#pragma once

#include <map>
#include <set>
#include <string>
#include <vector>

#include <yaml-cpp/yaml.h>

namespace Thane {
    struct StoredEntities {
        std::map<std::string, YAML::Node> Changed;
        std::set<std::string> Removed;
        std::vector<YAML::Node> Added;

        bool HasAdded(const std::string& id) const;

        void Save(YAML::Node& data) const;
        static bool IsReadable(const YAML::Node& data);
        static StoredEntities Load(const YAML::Node& data);
    };
}
