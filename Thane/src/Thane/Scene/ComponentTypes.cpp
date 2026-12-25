#include "ComponentTypes.h"

#include <algorithm>

#include <Utils/Logging.h>

namespace Thane {
    static std::vector<ComponentType> s_Types;

    void ComponentTypes::Register(const ComponentType& type) {
        for (const ComponentType& other : s_Types) {
            if (other.Name == type.Name && other.ID == type.ID)
                return;

            if (other.Name == type.Name || other.ID == type.ID) {
                LOG_ERR("[Scene] Couldn't register the component %s, because the name or the component is already registered\n", type.Name.c_str());
                return;
            }
        }

        s_Types.push_back(type);
    }

    const std::vector<ComponentType>& ComponentTypes::GetAll() {
        return s_Types;
    }

    const ComponentType* ComponentTypes::Find(const std::string& name) {
        auto type = std::find_if(s_Types.begin(), s_Types.end(), [&](const ComponentType& type) { return type.Name == name; });
        return type != s_Types.end() ? &*type : nullptr;
    }

    const ComponentType* ComponentTypes::Find(entt::id_type id) {
        auto type = std::find_if(s_Types.begin(), s_Types.end(), [&](const ComponentType& type) { return type.ID == id; });
        return type != s_Types.end() ? &*type : nullptr;
    }
}
