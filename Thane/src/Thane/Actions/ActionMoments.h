#pragma once

#include <functional>

#include <Events/EventListener.h>
#include "Actions.h"

namespace Thane {
    template<ActionMoment When, const char*... Names>
    struct ActionMomentEvent : ActionEvent {
        static_assert(sizeof...(Names) > 0, "Say which action it hears: Triggered<StrKey::Attack>");

        [[nodiscard]] static Listener Listen(const std::function<void(const ActionMomentEvent&)>& onMoment) {
            return Actions::Listen({ Names... }, When, [onMoment](const ActionEvent& event) { onMoment({ event }); });
        }
    };

    template<const char*... Names> using Started   = ActionMomentEvent<ActionMoment::Started, Names...>;
    template<const char*... Names> using Ongoing   = ActionMomentEvent<ActionMoment::Ongoing, Names...>;
    template<const char*... Names> using Triggered = ActionMomentEvent<ActionMoment::Triggered, Names...>;
    template<const char*... Names> using Stopped   = ActionMomentEvent<ActionMoment::Stopped, Names...>;
    template<const char*... Names> using Canceled  = ActionMomentEvent<ActionMoment::Canceled, Names...>;

    template<const char*... Names> using StartedListener   = EventListener<Started<Names...>>;
    template<const char*... Names> using OngoingListener   = EventListener<Ongoing<Names...>>;
    template<const char*... Names> using TriggeredListener = EventListener<Triggered<Names...>>;
    template<const char*... Names> using StoppedListener   = EventListener<Stopped<Names...>>;
    template<const char*... Names> using CanceledListener  = EventListener<Canceled<Names...>>;
}
