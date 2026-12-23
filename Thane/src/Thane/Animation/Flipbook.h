#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include <Asset/AssetRef.h>
#include <Asset/ImportedAsset.h>
#include <Asset/Sprite.h>
#include <Asset/TileSet.h>
#include <Core/Ref.h>
#include <Graphics/Texture.h>

namespace Thane {
    struct FlipbookPicture {
        std::string Name;
        std::vector<uint8_t> File;
    };

    struct FlipbookFrame {
        FlipbookPicture Picture;
        AssetRef<Thane::Sprite> Sprite;
        AssetRef<TileSet> Tiles;
        uint32_t Tile = 0;

        Ref<Thane::Sprite> PictureSprite;
        Ref<Texture2D> Texture;

        uint32_t HoldTicks = 1;
    };

    class Flipbook : public ImportedAsset {
    public:
        static constexpr const char* TypeName = "Flipbook";
        const char* GetTypeName() const override { return TypeName; }

        // Every .png in the folder, sorted by name
        bool Import(const std::filesystem::path& folder) override;

        void AddFrame(const Ref<Sprite>& sprite, uint32_t holdTicks = 1);
        void AddFrame(const Ref<TileSet>& tiles, uint32_t tile, uint32_t holdTicks = 1);
        void AddFrame(const Ref<Texture2D>& texture, uint32_t holdTicks = 1);

        void SetHoldTicks(uint32_t frame, uint32_t holdTicks);

        // For its pictures. A frame made from a Sprite keeps its own
        void SetPivot(const Vec2f& pivot);
        void SetPixelsPerUnit(float pixels);

        uint32_t GetFrameCount() const { return (uint32_t)m_Frames.size(); }
        const FlipbookFrame& GetFrame(uint32_t index) const { return m_Frames[index]; }
        const Ref<Sprite>& GetSprite(uint32_t index) const;
        const Ref<Texture2D>& GetTexture(uint32_t index) const;

        uint32_t GetTickCount() const;
        uint32_t GetFrameIndexAt(int64_t tick, bool loop) const;

        void Serialize(YAML::Node& data) const override;
        bool Deserialize(const YAML::Node& data, uint32_t version) override;

        void SerializeChunks(std::vector<BinaryAssetChunk>& chunks) const override;
        bool DeserializeChunks(std::vector<BinaryAssetChunk> chunks, uint32_t version) override;

    private:
        void AddFrame(FlipbookFrame frame, uint32_t holdTicks);
        void ResetPictureSprites();

        std::optional<Vec2f> m_Pivot;
        float m_PixelsPerUnit = Sprite::DefaultPixelsPerUnit;

        mutable std::vector<FlipbookFrame> m_Frames;
    };
}
