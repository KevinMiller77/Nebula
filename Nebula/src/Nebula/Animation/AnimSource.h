#pragma once

#include <map>
#include <string>

#include <Core/Ref.h>
#include "AnimSequence.h"

namespace Nebula {
    class AnimSource {
    public:
        Ref<AnimSequence> AddSequence(const std::string& name, uint32_t directionCount = 1);
        Ref<AnimSequence> GetSequence(const std::string& name) const;

    private:
        std::map<std::string, Ref<AnimSequence>> m_Sequences;
    };
}
