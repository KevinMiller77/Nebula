#include "AnimSequence.h"

#include <algorithm>
#include <cmath>

namespace Thane {
    AnimSequence::AnimSequence(const std::string& name, uint32_t directionCount)
        : m_Name(name), m_Directions(std::max(directionCount, 1u)) {}

    uint32_t AnimSequence::SlotFor(float angle) const {
        uint32_t count = (uint32_t)m_Directions.size();
        float slotSize = 360.0f / (float)count;
        float wrapped = std::fmod(std::fmod(angle, 360.0f) + 360.0f, 360.0f);

        return (uint32_t)std::floor(wrapped / slotSize + 0.5f) % count;
    }

    void AnimSequence::SetDirection(float angle, const Ref<Flipbook>& flipbook, bool flipX) {
        m_Directions[SlotFor(angle)] = { flipbook, flipX };
    }

    const Ref<Flipbook>& AnimSequence::GetFlipbook(float angle, bool* flipX) const {
        const DirectionEntry* entry = &m_Directions[SlotFor(angle)];

        if (!entry->Book) {
            for (const DirectionEntry& other : m_Directions) {
                if (other.Book) {
                    entry = &other;
                    break;
                }
            }
        }

        if (flipX)
            *flipX = entry->FlipX;

        return entry->Book;
    }

    float AnimSequence::GetLength(float angle) const {
        const Ref<Flipbook>& book = GetFlipbook(angle);

        return book && m_FramesPerSecond > 0.0f ? (float)book->GetTickCount() / m_FramesPerSecond : 0.0f;
    }

    int64_t AnimSequence::GetTickAt(float time) const {
        return (int64_t)std::floor(time * m_FramesPerSecond);
    }
}
