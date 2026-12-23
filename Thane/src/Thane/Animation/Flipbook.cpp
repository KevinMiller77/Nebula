#include "Flipbook.h"

#include <algorithm>
#include <cmath>
#include <filesystem>

#include <Graphics/TileSet.h>
#include <Utils/Logging.h>

namespace Thane {
    static constexpr char s_FrameExtension[] = ".png";

    Ref<Flipbook> Flipbook::FromFiles(const std::vector<std::string>& paths, float framesPerSecond) {
        Ref<Flipbook> flipbook = CreateRef<Flipbook>(framesPerSecond);
        for (const std::string& path : paths) {
            Ref<Texture2D> sprite = Texture2D::Create(path);
            if (!sprite || !sprite->IsValid()) {
                LOG_ERR("[Flipbook] Could not load %s\n", path.c_str());
                continue;
            }

            flipbook->AddFrame(sprite);
        }

        return flipbook;
    }

    Ref<Flipbook> Flipbook::FromFolder(const std::string& folder, float framesPerSecond) {
        std::vector<std::string> paths;
        std::error_code error;
        for (const auto& entry : std::filesystem::directory_iterator(folder, error)) {
            if (entry.is_regular_file() && entry.path().extension() == s_FrameExtension)
                paths.push_back(entry.path().string());
        }

        if (error)
            LOG_ERR("[Flipbook] Could not read folder %s\n", folder.c_str());

        std::sort(paths.begin(), paths.end());

        return FromFiles(paths, framesPerSecond);
    }

    Ref<Flipbook> Flipbook::FromTileSet(const Ref<TileSet>& tileSet, uint32_t firstTile, uint32_t count, float framesPerSecond) {
        Ref<Flipbook> flipbook = CreateRef<Flipbook>(framesPerSecond);
        for (uint32_t i = 0; i < count; i++)
            flipbook->AddFrame(tileSet->GetTile(firstTile + i));

        return flipbook;
    }

    void Flipbook::AddFrame(const Ref<Texture2D>& sprite, uint32_t holdFrames) {
        holdFrames = std::max(holdFrames, 1u);
        m_Frames.push_back({ sprite, holdFrames });
        m_TotalHoldFrames += holdFrames;
    }

    float Flipbook::GetLength() const {
        if (m_FramesPerSecond <= 0.0f)
            return 0.0f;

        return (float)m_TotalHoldFrames / m_FramesPerSecond;
    }

    uint32_t Flipbook::GetFrameIndexAt(float time, bool loop) const {
        if (m_Frames.empty() || m_FramesPerSecond <= 0.0f)
            return 0;

        int64_t tick = (int64_t)std::floor(time * m_FramesPerSecond);
        if (loop)
            tick = ((tick % m_TotalHoldFrames) + m_TotalHoldFrames) % m_TotalHoldFrames;
        else
            tick = std::clamp<int64_t>(tick, 0, m_TotalHoldFrames - 1);

        for (uint32_t i = 0; i < m_Frames.size(); i++) {
            tick -= m_Frames[i].HoldFrames;
            if (tick < 0)
                return i;
        }

        return (uint32_t)m_Frames.size() - 1;
    }

    Ref<Texture2D> Flipbook::GetSpriteAt(float time, bool loop) const {
        if (m_Frames.empty())
            return nullptr;

        return m_Frames[GetFrameIndexAt(time, loop)].Sprite;
    }
}
