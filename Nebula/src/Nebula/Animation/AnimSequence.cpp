#include "AnimSequence.h"

#include <algorithm>
#include <cmath>

#include <Utils/Logging.h>

namespace Nebula {
    float Direction::FromVector(const Vec2f& direction) {
        float angle = std::atan2(direction.Y, direction.X) * 180.0f / MATH_PI;
        if (angle < 0.0f)
            angle += 360.0f;

        return angle;
    }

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

        // Unset directions fall back to the first one that is set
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

        return book ? book->GetLength() : 0.0f;
    }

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
