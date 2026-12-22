#pragma once

#include <map>
#include <string>
#include <vector>

#include <Core/Ref.h>
#include <Math/Math.h>
#include "Flipbook.h"

namespace Nebula {
    // Angles in degrees, counter-clockwise from +X
    namespace Direction {
        constexpr float East = 0.0f;
        constexpr float NorthEast = 45.0f;
        constexpr float North = 90.0f;
        constexpr float NorthWest = 135.0f;
        constexpr float West = 180.0f;
        constexpr float SouthWest = 225.0f;
        constexpr float South = 270.0f;
        constexpr float SouthEast = 315.0f;

        float FromVector(const Vec2f& direction);
    }

    struct AnimNotify {
        uint32_t Frame = 0;
        std::string Name;
    };

    // One animation, drawn from up to N directions spread evenly around the circle
    class AnimSequence {
    public:
        AnimSequence(const std::string& name, uint32_t directionCount = 1);

        const std::string& GetName() const { return m_Name; }
        uint32_t GetDirectionCount() const { return (uint32_t)m_Directions.size(); }

        // flipX draws the flipbook mirrored, e.g. West art used for East
        void SetDirection(float angle, const Ref<Flipbook>& flipbook, bool flipX = false);
        void SetFlipbook(const Ref<Flipbook>& flipbook) { SetDirection(Direction::East, flipbook); }

        bool IsLooping() const { return m_Loop; }
        void SetLooping(bool loop) { m_Loop = loop; }

        void AddNotify(uint32_t frame, const std::string& name) { m_Notifies.push_back({ frame, name }); }
        const std::vector<AnimNotify>& GetNotifies() const { return m_Notifies; }

        const Ref<Flipbook>& GetFlipbook(float angle, bool* flipX = nullptr) const;
        float GetLength(float angle) const;

    private:
        struct DirectionEntry {
            Ref<Flipbook> Book;
            bool FlipX = false;
        };

        uint32_t SlotFor(float angle) const;

        std::string m_Name;
        std::vector<DirectionEntry> m_Directions;
        std::vector<AnimNotify> m_Notifies;
        bool m_Loop = true;
    };

    // The sequences one character can play, by name
    class AnimSource {
    public:
        Ref<AnimSequence> AddSequence(const std::string& name, uint32_t directionCount = 1);
        Ref<AnimSequence> GetSequence(const std::string& name) const;

    private:
        std::map<std::string, Ref<AnimSequence>> m_Sequences;
    };
}
