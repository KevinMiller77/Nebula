#pragma once

#include <string>
#include <type_traits>

#include <Asset/AssetTypes.h>
#include <Utils/TypeName.h>

#include "ComponentTypes.h"
#include "EntityTypes.h"
#include "ScriptTypes.h"

namespace Thane {
    template<typename T>
    void RegisterType(const std::string& name) {
        static_assert(!std::is_base_of_v<Asset, T>, "An asset's name is its TypeName. Register it without one, RegisterType<T>()");

        if constexpr (std::is_base_of_v<NativeScript, T>)
            ScriptTypes::Register<T>(name);
        else if constexpr (std::is_base_of_v<Entity, T>)
            EntityTypes::Register<T>(name);
        else
            ComponentTypes::Register<T>(name);
    }

    template<typename T>
    void RegisterType() {
        if constexpr (std::is_base_of_v<Asset, T>)
            AssetTypes::Register<T>();
        else
            RegisterType<T>(GetTypeName<T>());
    }

    template<typename... T>
    void RegisterTypes() { (RegisterType<T>(), ...); }
}
