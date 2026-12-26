#pragma once

#include <string>
#include <vector>

#include <Asset/Asset.h>
#include <Asset/AssetRef.h>
#include <Core/Ref.h>
#include <Math/Direction.h>
#include <Math/Math.h>
#include "Flipbook.h"

namespace Thane {
    struct AnimNotify {
        uint32_t Frame = 0;
        std::string Name;
    };

    class AnimSequence : public Asset {
    public:
        static constexpr const char* TypeName = "AnimSequence";
        const char* GetTypeName() const override { return TypeName; }

        AnimSequence(uint32_t directionCount = 1);

        uint32_t GetDirectionCount() const { return (uint32_t)m_Directions.size(); }

        void SetDirection(float angle, const Ref<Flipbook>& flipbook, bool flipX = false);
        void SetFlipbook(const Ref<Flipbook>& flipbook) { SetDirection(Direction::East, flipbook); }

        bool IsLooping() const { return m_Loop; }
        void SetLooping(bool loop);

        void SetFramesPerSecond(float framesPerSecond);
        float GetFramesPerSecond() const { return m_FramesPerSecond; }

        void AddNotify(uint32_t frame, const std::string& name);
        const std::vector<AnimNotify>& GetNotifies() const { return m_Notifies; }

        const Ref<Flipbook>& GetFlipbook(float angle, bool* flipX = nullptr) const;
        float GetLength(float angle) const;
        int64_t GetTickAt(float time) const;
        bool HasEndedAt(float time, float angle) const;

        void Serialize(YAML::Node& data) const override;
        bool Deserialize(const YAML::Node& data, uint32_t version) override;

    private:
        struct DirectionEntry {
            AssetRef<Flipbook> Book;
            bool FlipX = false;
        };

        uint32_t SlotFor(float angle) const;

        std::vector<DirectionEntry> m_Directions;
        std::vector<AnimNotify> m_Notifies;

        float m_FramesPerSecond = 12.0f;
        bool m_Loop = true;
    };
}
