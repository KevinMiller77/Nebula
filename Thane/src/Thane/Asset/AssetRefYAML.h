#pragma once

#include <string>

#include <yaml-cpp/yaml.h>

#include <Asset/AssetRef.h>
#include <Utils/Logging.h>

namespace YAML {
    template<typename T>
    struct convert<Thane::AssetRef<T>> {
        static Node encode(const Thane::AssetRef<T>& link) {
            return link.GetID().IsValid() ? Node(link.GetID().ToString()) : Node();
        }

        static bool decode(const Node& node, Thane::AssetRef<T>& link) {
            link = {};
            if (node.IsNull())
                return true;
            if (!node.IsScalar())
                return false;

            Thane::GUID id = Thane::GUID::FromString(node.as<std::string>());
            if (id.IsValid())
                link = Thane::AssetRef<T>(id);
            else
                LOG_ERR("[Asset] A link to a %s has the broken ID %s\n", T::TypeName, node.as<std::string>().c_str());

            return true;
        }
    };
}
