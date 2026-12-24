#pragma once

#include <cstdint>

#include <Core/Ref.h>

namespace Thane {
    struct EventChannel;

    class Listener {
    public:
        Listener() = default;
        ~Listener();

        Listener(Listener&& other) = default;
        Listener& operator=(Listener&& other);

        void Stop();
        bool IsListening() const;

    private:
        Listener(const Ref<EventChannel>& channel, uint64_t id, bool stopsWhenDestroyed)
            : m_Channel(channel), m_ID(id), m_StopsWhenDestroyed(stopsWhenDestroyed) {}

        // Can stop this listener, but doesn't when it is destroyed
        Listener GetHandle() const { return Listener(m_Channel, m_ID, false); }

        Ref<EventChannel> m_Channel;
        uint64_t m_ID = 0;
        bool m_StopsWhenDestroyed = true;

        friend class Events;
        friend class ScriptableEntity;
    };
}
