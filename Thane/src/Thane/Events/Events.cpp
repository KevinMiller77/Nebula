#include "Events.h"

#include <map>
#include <string>
#include <thread>

#ifndef _MSC_VER
#include <cstdlib>
#include <cxxabi.h>
#endif

#include <Utils/Logging.h>

namespace Thane {
    static constexpr int MaxDepth = 32;

    static const std::thread::id s_MainThread = std::this_thread::get_id();
    static int s_Depth = 0;
    static bool s_IsCircle = false;

    struct EventChannel {
        std::string EventName;

        // IDs only grow, so the map is in the order they started
        std::map<uint64_t, Ref<Events::OnAnyEvent>> Listeners;
        uint64_t LastID = 0;
    };

    static std::string GetTypeName(const std::type_info& type) {
#ifdef _MSC_VER
        return type.name();
#else
        int status = 0;
        char* readable = abi::__cxa_demangle(type.name(), nullptr, nullptr, &status);
        std::string name = readable ? readable : type.name();
        std::free(readable);

        return name;
#endif
    }

    static bool IsMainThread(const EventChannel& channel) {
        if (std::this_thread::get_id() == s_MainThread)
            return true;

        LOG_ERR("[Events] %s was used on another thread. Events only work on the main thread\n", channel.EventName.c_str());
        return false;
    }

    Listener::~Listener() {
        if (m_StopsWhenDestroyed)
            Stop();
    }

    Listener& Listener::operator=(Listener&& other) {
        if (this == &other)
            return *this;

        if (m_StopsWhenDestroyed)
            Stop();

        m_Channel = std::move(other.m_Channel);
        m_ID = other.m_ID;
        m_StopsWhenDestroyed = other.m_StopsWhenDestroyed;

        return *this;
    }

    void Listener::Stop() {
        if (!m_Channel)
            return;

        Ref<EventChannel> channel = std::move(m_Channel);
        auto removed = channel->Listeners.extract(m_ID);
    }

    bool Listener::IsListening() const {
        return m_Channel && m_Channel->Listeners.count(m_ID) > 0;
    }

    Ref<EventChannel> Events::CreateChannel(const std::type_info& type) {
        Ref<EventChannel> channel = CreateRef<EventChannel>();
        channel->EventName = GetTypeName(type);

        return channel;
    }

    Listener Events::Listen(const Ref<EventChannel>& channel, const OnAnyEvent& onEvent) {
        if (!IsMainThread(*channel))
            return {};

        uint64_t id = ++channel->LastID;
        channel->Listeners[id] = CreateRef<OnAnyEvent>(onEvent);

        return Listener(channel, id, true);
    }

    void Events::Send(EventChannel& channel, const void* event) {
        if (!IsMainThread(channel) || s_IsCircle)
            return;

        if (s_Depth == MaxDepth) {
            s_IsCircle = true;
            LOG_ERR("[Events] %s was sent inside %d other events, so its listeners probably send each other in a circle\n", channel.EventName.c_str(), MaxDepth);
            return;
        }

        s_Depth++;

        uint64_t newest = channel.LastID;
        auto next = channel.Listeners.begin();
        while (next != channel.Listeners.end() && next->first <= newest) {
            uint64_t id = next->first;

            // Kept while it runs, because it may stop itself
            Ref<OnAnyEvent> onEvent = next->second;
            (*onEvent)(event);

            next = channel.Listeners.upper_bound(id);
        }

        s_Depth--;
        if (s_Depth == 0)
            s_IsCircle = false;
    }
}
