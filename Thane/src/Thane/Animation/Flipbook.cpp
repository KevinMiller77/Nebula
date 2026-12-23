#include "Flipbook.h"

#include <algorithm>
#include <filesystem>

#include <Asset/TileSet.h>
#include <Utils/Logging.h>

namespace Thane {
    static constexpr char s_FrameExtension[] = ".png";

    Ref<Flipbook> Flipbook::FromFiles(const std::vector<std::string>& paths) {
        Ref<Flipbook> flipbook = CreateRef<Flipbook>();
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

    Ref<Flipbook> Flipbook::FromFolder(const std::string& folder) {
        std::vector<std::string> paths;
        std::error_code error;
        for (const auto& entry : std::filesystem::directory_iterator(folder, error)) {
            if (entry.is_regular_file() && entry.path().extension() == s_FrameExtension)
                paths.push_back(entry.path().string());
        }

        if (error)
            LOG_ERR("[Flipbook] Could not read folder %s\n", folder.c_str());

        std::sort(paths.begin(), paths.end());

        return FromFiles(paths);
    }

    Ref<Flipbook> Flipbook::FromTileSet(const Ref<TileSet>& tileSet, uint32_t firstTile, uint32_t count) {
        Ref<Flipbook> flipbook = CreateRef<Flipbook>();
        for (uint32_t i = 0; i < count; i++)
            flipbook->AddFrame(tileSet->GetTile(firstTile + i));

        return flipbook;
    }

    void Flipbook::AddFrame(const Ref<Texture2D>& sprite, uint32_t holdTicks) {
        holdTicks = std::max(holdTicks, 1u);
        m_Frames.push_back({ sprite, holdTicks });
        m_TickCount += holdTicks;
    }

    uint32_t Flipbook::GetFrameIndexAt(int64_t tick, bool loop) const {
        if (m_Frames.empty())
            return 0;

        if (loop)
            tick = ((tick % m_TickCount) + m_TickCount) % m_TickCount;
        else
            tick = std::clamp<int64_t>(tick, 0, m_TickCount - 1);

        for (uint32_t i = 0; i < m_Frames.size(); i++) {
            tick -= m_Frames[i].HoldTicks;
            if (tick < 0)
                return i;
        }

        return (uint32_t)m_Frames.size() - 1;
    }

    Ref<Texture2D> Flipbook::GetSpriteAt(int64_t tick, bool loop) const {
        if (m_Frames.empty())
            return nullptr;

        return m_Frames[GetFrameIndexAt(tick, loop)].Sprite;
    }
}
