#pragma once

#include <functional>
#include <typeinfo>

#include "Listener.h"

namespace Thane {
    class Events {
    public:
        template<typename T>
        [[nodiscard]] static Listener Listen(const std::function<void(const T&)>& onEvent) {
            return Listen(GetChannel<T>(), [onEvent](const void* event) { onEvent(*static_cast<const T*>(event)); });
        }

        template<typename T>
        static void Send(const T& event) { Send(*GetChannel<T>(), &event); }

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
