#pragma once

#include <string>
#include <vector>

#include <Core/Ref.h>
#include <Graphics/Texture.h>

namespace Nebula {
    class TileSet;

    struct FlipbookFrame {
        Ref<Texture2D> Sprite;
        uint32_t HoldFrames = 1;
    };

    class Flipbook {
    public:
        Flipbook(float framesPerSecond = 12.0f) : m_FramesPerSecond(framesPerSecond) {}

        static Ref<Flipbook> FromFiles(const std::vector<std::string>& paths, float framesPerSecond);
        // Every .png in the folder, sorted by name
        static Ref<Flipbook> FromFolder(const std::string& folder, float framesPerSecond);
        static Ref<Flipbook> FromTileSet(const Ref<TileSet>& tileSet, uint32_t firstTile, uint32_t count, float framesPerSecond);

        void AddFrame(const Ref<Texture2D>& sprite, uint32_t holdFrames = 1);

        float GetFramesPerSecond() const { return m_FramesPerSecond; }
        void SetFramesPerSecond(float framesPerSecond) { m_FramesPerSecond = framesPerSecond; }

        uint32_t GetFrameCount() const { return (uint32_t)m_Frames.size(); }
        const FlipbookFrame& GetFrame(uint32_t index) const { return m_Frames[index]; }

        float GetLength() const;
        uint32_t GetFrameIndexAt(float time, bool loop) const;
        Ref<Texture2D> GetSpriteAt(float time, bool loop) const;

    private:
        std::vector<FlipbookFrame> m_Frames;
        uint32_t m_TotalHoldFrames = 0;
        float m_FramesPerSecond;
    };
}
