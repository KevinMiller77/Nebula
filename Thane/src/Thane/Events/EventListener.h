#pragma once

#include "Events.h"

namespace Thane {
    class ScriptableEntity;

    // A script hears after its OnCreate, anything else from when it is made
    class LifelongListener {
    public:
        LifelongListener() = default;
        virtual ~LifelongListener() = default;

        LifelongListener(const LifelongListener&) = delete;
        LifelongListener& operator=(const LifelongListener&) = delete;

    protected:
        void Hear(const std::function<void()>& run);

    private:
        ScriptableEntity* m_Script = nullptr;

        friend class Scene;
    };

    template<typename Event>
    class HearsEvent : public virtual LifelongListener {
    protected:
        HearsEvent() {
            m_Listener = Events::Listen<Event>([this](const Event& event) { Hear([&] { OnEvent(event); }); });
        }

        virtual void OnEvent(const Event& event) = 0;

    private:
        Listener m_Listener;
    };

    template<typename... EventTypes>
    class EventListener : public HearsEvent<EventTypes>... {};
}
