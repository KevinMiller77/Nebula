#pragma once

#include <functional>
#include <type_traits>
#include <typeinfo>

#include "Listener.h"

namespace Thane {
    template<typename T, typename = void>
    struct IsPartOfEvent : std::false_type {};

    template<typename T>
    struct IsPartOfEvent<T, std::void_t<decltype(T::Listen(std::function<void(const T&)>()))>> : std::true_type {};

    class Events {
    public:
        template<typename T>
        [[nodiscard]] static Listener Listen(const std::function<void(const T&)>& onEvent) {
            if constexpr (IsPartOfEvent<T>::value)
                return T::Listen(onEvent);
            else
                return Listen(GetChannel<T>(), [onEvent](const void* event) { onEvent(*static_cast<const T*>(event)); });
        }

        template<typename T>
        static void Send(const T& event) {
            static_assert(!IsPartOfEvent<T>::value, "Nobody would hear this. Send the event it is a part of");
            Send(*GetChannel<T>(), &event);
        }

    private:
        using OnAnyEvent = std::function<void(const void*)>;

        template<typename T>
        static const Ref<EventChannel>& GetChannel() {
            static const Ref<EventChannel> channel = CreateChannel(typeid(T));
            return channel;
        }

        static Ref<EventChannel> CreateChannel(const std::type_info& type);
        static Listener Listen(const Ref<EventChannel>& channel, const OnAnyEvent& onEvent);
        static void Send(EventChannel& channel, const void* event);

        friend struct EventChannel;
    };
}
