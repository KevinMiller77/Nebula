#pragma once

#include <string>
#include <typeinfo>

#include "Scriptable.h"

namespace Thane {
    class ScriptTypes {
    public:
        using CreateScript = ScriptableEntity* (*)();

        template<typename T>
        static ScriptableEntity* Create() { return new T(); }

        template<typename T>
        static void Register(const std::string& name) { Register(name, typeid(T), &Create<T>); }

        static CreateScript Find(const std::string& name);

        template<typename T>
        static std::string GetName() { return GetName(typeid(T)); }

    private:
        static void Register(const std::string& name, const std::type_info& type, CreateScript create);
        static std::string GetName(const std::type_info& type);
    };
}
