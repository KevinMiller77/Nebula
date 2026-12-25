#include "EntityTypes.h"

#include <map>

#include <Utils/Logging.h>

namespace Thane {
    static std::map<std::string, entt::id_type> s_Types;

    void EntityTypes::Register(const std::string& name, entt::id_type id) {
        if (s_Types.count(name) > 0 && s_Types.at(name) == id)
            return;

        if (s_Types.count(name) > 0 || !GetName(id).empty())
            LOG_ERR("[Scene] Couldn't register the entity type %s, because the name or the type is already registered\n", name.c_str());
        else
            s_Types[name] = id;
    }

    std::string EntityTypes::GetName(entt::id_type id) {
        for (const auto& [name, other] : s_Types) {
            if (other == id)
                return name;
        }

        return "";
    }

    entt::id_type EntityTypes::Find(const std::string& name) {
        auto type = s_Types.find(name);
        return type != s_Types.end() ? type->second : 0;
    }
}
