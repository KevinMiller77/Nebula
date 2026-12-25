#pragma once

#include <string>

#include <entt/entt.hpp>

namespace Thane {
    class EntityTypes {
    public:
        template<typename T>
        static void Register(const std::string& name) { Register(name, entt::type_info<T>::id()); }

        static std::string GetName(entt::id_type id);
        static entt::id_type Find(const std::string& name);

    private:
        static void Register(const std::string& name, entt::id_type id);
    };
}
