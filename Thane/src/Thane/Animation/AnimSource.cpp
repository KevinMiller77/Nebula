#include "AnimSource.h"

#include <yaml-cpp/yaml.h>

#include <Asset/AssetRefYAML.h>
#include <Utils/Logging.h>
#include <Utils/UniqueName.h>

namespace Thane {
    static constexpr char s_DefaultSequenceName[] = "Sequence";

    namespace AnimSourceKeys {
        constexpr char Sequences[] = "Sequences";
    }

    std::string AnimSource::AddSequence(const std::string& name, const Ref<AnimSequence>& sequence) {
        UniqueName unique(name, s_DefaultSequenceName);
        for (const auto& [taken, other] : m_Sequences)
            unique.Avoid(taken);

        m_Sequences[unique.Get()] = sequence;
        MarkDirty();

        return unique.Get();
    }

    Ref<AnimSequence> AnimSource::AddSequence(const std::string& name, uint32_t directionCount) {
        Ref<AnimSequence> sequence = CreateRef<AnimSequence>(directionCount);
        AddSequence(name, sequence);

        return sequence;
    }

    Ref<AnimSequence> AnimSource::GetSequence(const std::string& name) const {
        auto it = m_Sequences.find(name);
        if (it == m_Sequences.end()) {
            LOG_ERR("[AnimSource] No sequence named %s\n", name.c_str());
            return nullptr;
        }

        return it->second.Get();
    }

    void AnimSource::Serialize(YAML::Node& data) const {
        for (const auto& [name, sequence] : m_Sequences)
            data[AnimSourceKeys::Sequences][name] = sequence;
    }

    bool AnimSource::Deserialize(const YAML::Node& data, uint32_t version) {
        for (const auto& saved : data[AnimSourceKeys::Sequences])
            m_Sequences[saved.first.as<std::string>()] = saved.second.as<AssetRef<AnimSequence>>();

        return true;
    }
}
