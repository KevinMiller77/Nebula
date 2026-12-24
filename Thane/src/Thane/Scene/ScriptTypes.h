#pragma once

#include <string>
#include <type_traits>
#include <typeinfo>

#include "Scriptable.h"

namespace Thane {
    class ScriptTypes {
    public:
        using CreateScript = ScriptableEntity* (*)();

        template<typename T>
        static ScriptableEntity* Create() {
            ScriptableEntity* script = new T();
            script->m_HasUpdate = HasUpdate<T>();
            script->m_HasFixedUpdate = HasFixedUpdate<T>();

            return script;
        }

        template<typename T>
        static void Register(const std::string& name) { Register(name, typeid(T), &Create<T>); }

        static CreateScript Find(const std::string& name);

        template<typename T>
        static std::string GetName() { return GetName(typeid(T)); }

        template<typename T>
        static constexpr bool HasUpdate() { return OverridesUpdate<T>(0); }
        template<typename T>
        static constexpr bool HasFixedUpdate() { return OverridesFixedUpdate<T>(0); }

    private:
        using UpdateMethod = void (ScriptableEntity::*)(float);

        // The second of each pair is picked when T has its own, but hides it
        template<typename T>
        static constexpr auto OverridesUpdate(int) -> decltype(&T::OnUpdate, bool()) { return !std::is_same_v<decltype(&T::OnUpdate), UpdateMethod>; }
        template<typename T>
        static constexpr bool OverridesUpdate(...) { return true; }

        template<typename T>
        static constexpr auto OverridesFixedUpdate(int) -> decltype(&T::OnFixedUpdate, bool()) { return !std::is_same_v<decltype(&T::OnFixedUpdate), UpdateMethod>; }
        template<typename T>
        static constexpr bool OverridesFixedUpdate(...) { return true; }

        static void Register(const std::string& name, const std::type_info& type, CreateScript create);
        static std::string GetName(const std::type_info& type);
    };
}
