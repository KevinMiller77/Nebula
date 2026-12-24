#include "AnimSequence.h"

#include <algorithm>
#include <cmath>

#include <yaml-cpp/yaml.h>

#include <Asset/AssetRefYAML.h>
#include <Core/ThaneCommon.h>
#include <Utils/TextYAML.h>

namespace Thane {
    static constexpr int s_MaxDirections = 360;
    static constexpr char s_DefaultNotifyName[] = "Notify";

    StrKey( DirectionCount  );
    StrKey( Directions      );
    StrKey( Angle           );
    StrKey( Flipbook        );
    StrKey( FlipX           );

    StrKey( FramesPerSecond );
    StrKey( Loop            );

    StrKey( Notifies        );
    StrKey( Frame           );
    StrKey( Name            );

    AnimSequence::AnimSequence(uint32_t directionCount)
        : m_Directions(std::max(directionCount, 1u)) {}

    uint32_t AnimSequence::SlotFor(float angle) const {
        uint32_t count = (uint32_t)m_Directions.size();
        float slotSize = 360.0f / (float)count;
        float wrapped = std::fmod(std::fmod(angle, 360.0f) + 360.0f, 360.0f);

        return (uint32_t)std::floor(wrapped / slotSize + 0.5f) % count;
    }

    void AnimSequence::SetDirection(float angle, const Ref<Flipbook>& flipbook, bool flipX) {
        m_Directions[SlotFor(angle)] = { flipbook, flipX };
        MarkDirty();
    }

    void AnimSequence::SetLooping(bool loop) {
        m_Loop = loop;
        MarkDirty();
    }

    void AnimSequence::SetFramesPerSecond(float framesPerSecond) {
        m_FramesPerSecond = framesPerSecond;
        MarkDirty();
    }

    void AnimSequence::AddNotify(uint32_t frame, const std::string& name) {
        m_Notifies.push_back({ frame, name.empty() ? s_DefaultNotifyName : name });
        MarkDirty();
    }

    const Ref<Flipbook>& AnimSequence::GetFlipbook(float angle, bool* flipX) const {
        const DirectionEntry* entry = &m_Directions[SlotFor(angle)];

        if (!entry->Book.Get()) {
            for (const DirectionEntry& other : m_Directions) {
                if (other.Book.Get()) {
                    entry = &other;
                    break;
                }
            }
        }

        if (flipX)
            *flipX = entry->FlipX;

        return entry->Book.Get();
    }

    float AnimSequence::GetLength(float angle) const {
        const Ref<Flipbook>& book = GetFlipbook(angle);

        return book && m_FramesPerSecond > 0.0f ? (float)book->GetTickCount() / m_FramesPerSecond : 0.0f;
    }

    int64_t AnimSequence::GetTickAt(float time) const {
        return (int64_t)std::floor(time * m_FramesPerSecond);
    }

    void AnimSequence::Serialize(YAML::Node& data) const {
        data[StrKey::DirectionCount] = GetDirectionCount();

        for (size_t i = 0; i < m_Directions.size(); i++) {
            const DirectionEntry& direction = m_Directions[i];
            if (!direction.Book.GetID().IsValid())
                continue;

            YAML::Node saved;
            saved[StrKey::Angle] = 360.0f * (float)i / (float)m_Directions.size();
            saved[StrKey::Flipbook] = direction.Book;
            if (direction.FlipX)
                saved[StrKey::FlipX] = true;

            data[StrKey::Directions].push_back(saved);
        }

        data[StrKey::FramesPerSecond] = m_FramesPerSecond;
        data[StrKey::Loop] = m_Loop;

        for (const AnimNotify& notify : m_Notifies) {
            YAML::Node saved;
            saved[StrKey::Frame] = notify.Frame;
            saved[StrKey::Name] = notify.Name;

            data[StrKey::Notifies].push_back(saved);
        }
    }

    bool AnimSequence::Deserialize(const YAML::Node& data, uint32_t version) {
        int directionCount = data[StrKey::DirectionCount].as<int>(1);
        m_FramesPerSecond = data[StrKey::FramesPerSecond].as<float>();
        m_Loop = data[StrKey::Loop].as<bool>(true);

        if (directionCount < 1 || directionCount > s_MaxDirections || m_FramesPerSecond <= 0.0f)
            return false;

        m_Directions.resize((size_t)directionCount);
        for (const YAML::Node& saved : data[StrKey::Directions]) {
            DirectionEntry& direction = m_Directions[SlotFor(saved[StrKey::Angle].as<float>())];
            direction.Book = saved[StrKey::Flipbook].as<AssetRef<Flipbook>>();
            direction.FlipX = saved[StrKey::FlipX].as<bool>(false);
        }

        for (const YAML::Node& saved : data[StrKey::Notifies])
            AddNotify(saved[StrKey::Frame].as<uint32_t>(), ReadText(saved[StrKey::Name]));

        return true;
    }
}
