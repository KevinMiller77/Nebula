#include "Flipbook.h"

#include <algorithm>

#include <yaml-cpp/yaml.h>

#include <Asset/AssetRefYAML.h>
#include <Asset/TextureAsset.h>
#include <Graphics/Image.h>
#include <Math/MathYAML.h>
#include <Utils/FileIO.h>
#include <Utils/Logging.h>

namespace Thane {
    static constexpr char s_PictureExtension[] = ".png";

    namespace FlipbookKeys {
        constexpr char Pivot[]         = "Pivot";
        constexpr char PixelsPerUnit[] = "PixelsPerUnit";

        constexpr char Frames[]        = "Frames";

        constexpr char Picture[]       = "Picture";
        constexpr char Sprite[]        = "Sprite";
        constexpr char TileSet[]       = "TileSet";
        constexpr char Tile[]          = "Tile";

        constexpr char HoldTicks[]     = "HoldTicks";
    }

    bool Flipbook::Import(const std::filesystem::path& folder) {
        std::vector<std::filesystem::path> paths;

        std::error_code error;
        for (std::filesystem::directory_iterator file(folder, error), end; !error && file != end; file.increment(error)) {
            if (file->path().extension() == s_PictureExtension)
                paths.push_back(file->path());
        }

        if (error || paths.empty()) {
            LOG_ERR("[Flipbook] There are no %s files in %s\n", s_PictureExtension, folder.u8string().c_str());
            return false;
        }

        std::sort(paths.begin(), paths.end());

        std::vector<FlipbookFrame> frames;
        for (const std::filesystem::path& path : paths) {
            FlipbookFrame frame;
            frame.Picture.Name = path.filename().u8string();

            if (!LoadFile(path, frame.Picture.File) || !Image::Decode(frame.Picture.File).Loaded) {
                LOG_ERR("[Flipbook] %s isn't a picture\n", path.u8string().c_str());
                return false;
            }

            for (const FlipbookFrame& old : m_Frames) {
                if (old.Picture.Name == frame.Picture.Name)
                    frame.HoldTicks = old.HoldTicks;
            }

            frames.push_back(std::move(frame));
        }

        bool isSame = std::equal(frames.begin(), frames.end(), m_Frames.begin(), m_Frames.end(), [](const FlipbookFrame& a, const FlipbookFrame& b) {
            return a.Picture.Name == b.Picture.Name && a.Picture.File == b.Picture.File;
        });
        if (isSame)
            return true;

        m_Frames = std::move(frames);
        MarkDirty();

        return true;
    }

    void Flipbook::AddFrame(FlipbookFrame frame, uint32_t holdTicks) {
        frame.HoldTicks = std::max(holdTicks, 1u);
        m_Frames.push_back(std::move(frame));
        MarkDirty();
    }

    void Flipbook::AddFrame(const Ref<Sprite>& sprite, uint32_t holdTicks) {
        FlipbookFrame frame;
        frame.Sprite = sprite;
        AddFrame(std::move(frame), holdTicks);
    }

    void Flipbook::AddFrame(const Ref<TileSet>& tiles, uint32_t tile, uint32_t holdTicks) {
        FlipbookFrame frame;
        frame.Tiles = tiles;
        frame.Tile = tile;
        AddFrame(std::move(frame), holdTicks);
    }

    void Flipbook::AddFrame(const Ref<Texture2D>& texture, uint32_t holdTicks) {
        FlipbookFrame frame;
        frame.Texture = texture;
        AddFrame(std::move(frame), holdTicks);
    }

    void Flipbook::SetHoldTicks(uint32_t frame, uint32_t holdTicks) {
        m_Frames[frame].HoldTicks = std::max(holdTicks, 1u);
        MarkDirty();
    }

    void Flipbook::SetPivot(const Vec2f& pivot) {
        m_Pivot = pivot;
        ResetPictureSprites();
        MarkDirty();
    }

    void Flipbook::SetPixelsPerUnit(float pixels) {
        m_PixelsPerUnit = pixels;
        ResetPictureSprites();
        MarkDirty();
    }

    void Flipbook::ResetPictureSprites() {
        for (FlipbookFrame& frame : m_Frames)
            frame.PictureSprite = nullptr;
    }

    const Ref<Sprite>& Flipbook::GetSprite(uint32_t index) const {
        FlipbookFrame& frame = m_Frames[index];
        if (frame.Picture.File.empty())
            return frame.Sprite.Get();

        if (!frame.PictureSprite) {
            Ref<TextureAsset> picture = CreateRef<TextureAsset>();
            picture->SetFile(frame.Picture.File);

            frame.PictureSprite = Sprite::Create(picture);
            frame.PictureSprite->SetPixelsPerUnit(m_PixelsPerUnit);
            if (m_Pivot)
                frame.PictureSprite->SetPivot(*m_Pivot);
        }

        return frame.PictureSprite;
    }

    const Ref<Texture2D>& Flipbook::GetTexture(uint32_t index) const {
        FlipbookFrame& frame = m_Frames[index];
        if (frame.Texture)
            return frame.Texture;

        if (const Ref<Sprite>& sprite = GetSprite(index))
            frame.Texture = sprite->GetTexture();
        else if (frame.Tiles.Get())
            frame.Texture = frame.Tiles.Get()->GetTile(frame.Tile);

        return frame.Texture;
    }

    uint32_t Flipbook::GetTickCount() const {
        uint32_t ticks = 0;
        for (const FlipbookFrame& frame : m_Frames)
            ticks += frame.HoldTicks;

        return ticks;
    }

    uint32_t Flipbook::GetFrameIndexAt(int64_t tick, bool loop) const {
        if (m_Frames.empty())
            return 0;

        int64_t count = GetTickCount();
        tick = loop ? ((tick % count) + count) % count : std::clamp<int64_t>(tick, 0, count - 1);

        uint32_t index = 0;
        while (tick >= m_Frames[index].HoldTicks)
            tick -= m_Frames[index++].HoldTicks;

        return index;
    }

    void Flipbook::Serialize(YAML::Node& data) const {
        if (m_Pivot)
            data[FlipbookKeys::Pivot] = *m_Pivot;
        data[FlipbookKeys::PixelsPerUnit] = m_PixelsPerUnit;

        for (const FlipbookFrame& frame : m_Frames) {
            YAML::Node saved;

            if (frame.Sprite.GetID().IsValid()) {
                saved[FlipbookKeys::Sprite] = frame.Sprite;
            } else if (frame.Tiles.GetID().IsValid()) {
                saved[FlipbookKeys::TileSet] = frame.Tiles;
                saved[FlipbookKeys::Tile] = frame.Tile;
            } else if (!frame.Picture.File.empty()) {
                saved[FlipbookKeys::Picture] = frame.Picture.Name;
            } else {
                LOG_ERR("[Flipbook] %s has a frame made from a plain texture, so the frame isn't saved\n", GetCodeName().c_str());
                continue;
            }

            if (frame.HoldTicks != 1)
                saved[FlipbookKeys::HoldTicks] = frame.HoldTicks;

            data[FlipbookKeys::Frames].push_back(saved);
        }
    }

    bool Flipbook::Deserialize(const YAML::Node& data, uint32_t version) {
        m_PixelsPerUnit = data[FlipbookKeys::PixelsPerUnit].as<float>(m_PixelsPerUnit);
        if (!(m_PixelsPerUnit > 0.0f))
            return false;

        if (data[FlipbookKeys::Pivot])
            m_Pivot = data[FlipbookKeys::Pivot].as<Vec2f>();

        for (const YAML::Node& saved : data[FlipbookKeys::Frames]) {
            FlipbookFrame frame;
            frame.HoldTicks = saved[FlipbookKeys::HoldTicks].as<uint32_t>(1);
            if (frame.HoldTicks == 0)
                return false;

            if (saved[FlipbookKeys::Sprite]) {
                frame.Sprite = saved[FlipbookKeys::Sprite].as<AssetRef<Sprite>>();
            } else if (saved[FlipbookKeys::TileSet]) {
                frame.Tiles = saved[FlipbookKeys::TileSet].as<AssetRef<TileSet>>();
                frame.Tile = saved[FlipbookKeys::Tile].as<uint32_t>();
            } else {
                frame.Picture.Name = saved[FlipbookKeys::Picture].as<std::string>();
            }

            m_Frames.push_back(std::move(frame));
        }

        return true;
    }

    void Flipbook::SerializeChunks(std::vector<BinaryAssetChunk>& chunks) const {
        for (const FlipbookFrame& frame : m_Frames) {
            if (!frame.Picture.File.empty())
                chunks.push_back({ frame.Picture.Name, frame.Picture.File });
        }
    }

    bool Flipbook::DeserializeChunks(std::vector<BinaryAssetChunk> chunks, uint32_t version) {
        for (FlipbookFrame& frame : m_Frames) {
            for (BinaryAssetChunk& chunk : chunks) {
                if (chunk.Name == frame.Picture.Name)
                    frame.Picture.File = std::move(chunk.Data);
            }

            if (!frame.Picture.Name.empty() && frame.Picture.File.empty())
                return false;
        }

        return true;
    }
}
