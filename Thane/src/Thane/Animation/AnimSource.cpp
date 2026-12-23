#include "AnimSource.h"

#include <yaml-cpp/yaml.h>

#include <Utils/Logging.h>

namespace Thane {
    namespace AnimSourceKeys {
        constexpr char Sequences[] = "Sequences";
    }

    void AnimSource::AddSequence(const std::string& name, const Ref<AnimSequence>& sequence) {
        m_Sequences[name] = sequence;
        MarkDirty();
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
            data[AnimSourceKeys::Sequences][name] = sequence.GetID().ToString();
    }

    bool AnimSource::Deserialize(const YAML::Node& data, uint32_t version) {
        for (const auto& saved : data[AnimSourceKeys::Sequences])
            m_Sequences[saved.first.as<std::string>()] = AssetRef<AnimSequence>(GUID::FromString(saved.second.as<std::string>()));

        return true;
    }
}
