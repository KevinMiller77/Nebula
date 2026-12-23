#pragma once

#include <string>
#include <vector>

#include <Core/Ref.h>
#include <Math/Direction.h>
#include <Math/Math.h>
#include "Flipbook.h"

namespace Thane {
    struct AnimNotify {
        uint32_t Frame = 0;
        std::string Name;
    };

    class AnimSequence {
    public:
        AnimSequence(const std::string& name, uint32_t directionCount = 1);

        const std::string& GetName() const { return m_Name; }
        uint32_t GetDirectionCount() const { return (uint32_t)m_Directions.size(); }

        void SetDirection(float angle, const Ref<Flipbook>& flipbook, bool flipX = false);
        void SetFlipbook(const Ref<Flipbook>& flipbook) { SetDirection(Direction::East, flipbook); }

        bool IsLooping() const { return m_Loop; }
        void SetLooping(bool loop) { m_Loop = loop; }

        void SetFramesPerSecond(float framesPerSecond) { m_FramesPerSecond = framesPerSecond; }
        float GetFramesPerSecond() const { return m_FramesPerSecond; }

        void AddNotify(uint32_t frame, const std::string& name) { m_Notifies.push_back({ frame, name }); }
        const std::vector<AnimNotify>& GetNotifies() const { return m_Notifies; }

        const Ref<Flipbook>& GetFlipbook(float angle, bool* flipX = nullptr) const;
        float GetLength(float angle) const;
        int64_t GetTickAt(float time) const;

    private:
        struct DirectionEntry {
            Ref<Flipbook> Book;
            bool FlipX = false;
        };

        uint32_t SlotFor(float angle) const;

        std::string m_Name;

        std::vector<DirectionEntry> m_Directions;
        std::vector<AnimNotify> m_Notifies;

        float m_FramesPerSecond = 12.0f;
        bool m_Loop = true;
    };
}
