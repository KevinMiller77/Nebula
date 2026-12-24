#include "Scriptable.h"

#include <algorithm>

#include "Scene.h"

namespace Thane {
    void ScriptableEntity::SetUpdating(bool updating) {
        m_IsUpdating = updating;

        if (Scene* scene = GetScene())
            scene->ListUpdates(*this);
    }

    Listener ScriptableEntity::KeepListener(Listener listener) {
        auto stopped = std::remove_if(m_Listeners.begin(), m_Listeners.end(), [](const Listener& kept) { return !kept.IsListening(); });
        m_Listeners.erase(stopped, m_Listeners.end());

        Listener handle = listener.GetHandle();
        m_Listeners.push_back(std::move(listener));

        return handle;
    }

    void ScriptableEntity::RunSafely(const std::function<void()>& run) {
        if (Scene* scene = GetScene())
            scene->RunScripts({ this }, [&](ScriptableEntity&) { run(); });
    }
}
