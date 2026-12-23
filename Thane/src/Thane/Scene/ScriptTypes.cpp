#include "ScriptTypes.h"

#include <typeindex>
#include <unordered_map>

#include <Utils/Logging.h>

namespace Thane {
    static std::unordered_map<std::string, ScriptTypes::CreateScript> s_CreateByName;
    static std::unordered_map<std::type_index, std::string> s_NameByType;

    void ScriptTypes::Register(const std::string& name, const std::type_info& type, CreateScript create) {
        auto registered = s_NameByType.find(type);
        if (registered != s_NameByType.end() && registered->second == name)
            return;

        if (registered != s_NameByType.end() || Find(name)) {
            LOG_ERR("[Scene] Couldn't register the script %s, because the name or the script is already registered\n", name.c_str());
            return;
        }

        s_CreateByName[name] = create;
        s_NameByType[type] = name;
    }

    ScriptTypes::CreateScript ScriptTypes::Find(const std::string& name) {
        auto create = s_CreateByName.find(name);
        return create != s_CreateByName.end() ? create->second : nullptr;
    }

    std::string ScriptTypes::GetName(const std::type_info& type) {
        auto name = s_NameByType.find(type);
        return name != s_NameByType.end() ? name->second : "";
    }
}
