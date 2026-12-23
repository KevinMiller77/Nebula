#include "AnimSource.h"

#include <Utils/Logging.h>

namespace Nebula {
    Ref<AnimSequence> AnimSource::AddSequence(const std::string& name, uint32_t directionCount) {
        Ref<AnimSequence> sequence = CreateRef<AnimSequence>(name, directionCount);
        m_Sequences[name] = sequence;

        return sequence;
    }

    Ref<AnimSequence> AnimSource::GetSequence(const std::string& name) const {
        auto it = m_Sequences.find(name);
        if (it == m_Sequences.end()) {
            LOG_ERR("[AnimSource] No sequence named %s\n", name.c_str());
            return nullptr;
        }

        return it->second;
    }
}
