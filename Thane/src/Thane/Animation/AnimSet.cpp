#include "AnimSet.h"

#include <yaml-cpp/yaml.h>

#include <Asset/AssetRefYAML.h>
#include <Core/ThaneCommon.h>
#include <Utils/Logging.h>
#include <Utils/UsedNames.h>

namespace Thane {
    static constexpr char s_DefaultSequenceName[] = "Sequence";

    Str( Sequences );

    std::string AnimSet::AddSequence(const std::string& name, const Ref<AnimSequence>& sequence) {
        UsedNames used;
        for (const auto& [usedName, other] : m_Sequences)
            used.Add(usedName);

        std::string free = used.FindFree(name, s_DefaultSequenceName);
        m_Sequences[free] = sequence;
        MarkDirty();

        return free;
    }

    Ref<AnimSequence> AnimSet::AddSequence(const std::string& name, uint32_t directionCount) {
        Ref<AnimSequence> sequence = CreateRef<AnimSequence>(directionCount);
        AddSequence(name, sequence);

        return sequence;
    }

    Ref<AnimSequence> AnimSet::GetSequence(const std::string& name) const {
        auto it = m_Sequences.find(name);
        if (it == m_Sequences.end()) {
            LOG_ERR("[AnimSet] No sequence named %s\n", name.c_str());
            return nullptr;
        }

        return it->second.Get();
    }

    void AnimSet::Serialize(YAML::Node& data) const {
        for (const auto& [name, sequence] : m_Sequences)
            data[Str::Sequences][name] = sequence;
    }

    bool AnimSet::Deserialize(const YAML::Node& data, uint32_t version) {
        for (const auto& saved : data[Str::Sequences])
            m_Sequences[saved.first.as<std::string>()] = saved.second.as<AssetRef<AnimSequence>>();

        return true;
    }
}
