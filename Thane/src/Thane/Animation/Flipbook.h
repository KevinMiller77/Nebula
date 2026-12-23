#pragma once

#include <string>
#include <vector>

#include <Core/Ref.h>
#include <Graphics/Texture.h>

namespace Thane {
    class TileSet;

    struct FlipbookFrame {
        Ref<Texture2D> Sprite;
        uint32_t HoldTicks = 1;
    };

    class Flipbook {
    public:
        static Ref<Flipbook> FromFiles(const std::vector<std::string>& paths);
        // Every .png in the folder, sorted by name
        static Ref<Flipbook> FromFolder(const std::string& folder);
        static Ref<Flipbook> FromTileSet(const Ref<TileSet>& tileSet, uint32_t firstTile, uint32_t count);

        void AddFrame(const Ref<Texture2D>& sprite, uint32_t holdTicks = 1);

        uint32_t GetFrameCount() const { return (uint32_t)m_Frames.size(); }
        const FlipbookFrame& GetFrame(uint32_t index) const { return m_Frames[index]; }

        uint32_t GetTickCount() const { return m_TickCount; }
        uint32_t GetFrameIndexAt(int64_t tick, bool loop) const;
        Ref<Texture2D> GetSpriteAt(int64_t tick, bool loop) const;

    private:
        std::vector<FlipbookFrame> m_Frames;
        uint32_t m_TickCount = 0;
    };
}
