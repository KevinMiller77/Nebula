#include "EventListener.h"

#include <Scene/NativeScript.h>

namespace Thane {
    void LifelongListener::Hear(const std::function<void()>& run) {
        if (!m_Script)
            run();
        else if (m_Script->m_IsCreated)
            m_Script->RunSafely(run);
    }
}
