#pragma once

#include <tuple>
#include <type_traits>

namespace Thane {
    template<typename Method>
    struct MethodTraits;

    template<typename ClassType, typename Result, typename... Args>
    struct MethodTraits<Result (ClassType::*)(Args...)> {
        using Class = ClassType;
        using FirstArg = std::decay_t<std::tuple_element_t<0, std::tuple<Args..., void>>>;
    };

    template<typename ClassType, typename Result, typename... Args>
    struct MethodTraits<Result (ClassType::*)(Args...) const> : MethodTraits<Result (ClassType::*)(Args...)> {};
}
