#pragma once

#include <cstdint>

#include <Core/Ref.h>

namespace Thane {
    struct EventChannel;

    class Listener {
    public:
        Listener() = default;
        ~Listener() { Stop(); }

        Listener(Listener&& other) = default;
        Listener& operator=(Listener&& other);

        void Stop();
        bool IsListening() const { return m_Channel != nullptr; }

    private:
        Listener(const Ref<EventChannel>& channel, uint64_t id) : m_Channel(channel), m_ID(id) {}

        Ref<EventChannel> m_Channel;
        uint64_t m_ID = 0;

        friend class Events;
    };
}
