#pragma once

#include <map>
#include <string>

#include <Asset/Asset.h>
#include <Asset/AssetRef.h>
#include <Core/Ref.h>
#include "AnimSequence.h"

namespace Thane {
    class AnimSource : public Asset {
    public:
        static constexpr const char* TypeName = "AnimSource";
        const char* GetTypeName() const override { return TypeName; }

        // Gives back the name it got, which has a number if the wanted one was taken
        std::string AddSequence(const std::string& name, const Ref<AnimSequence>& sequence);
        Ref<AnimSequence> AddSequence(const std::string& name, uint32_t directionCount = 1);
        Ref<AnimSequence> GetSequence(const std::string& name) const;

        void Serialize(YAML::Node& data) const override;
        bool Deserialize(const YAML::Node& data, uint32_t version) override;

    private:
        std::map<std::string, AssetRef<AnimSequence>> m_Sequences;
    };
}
