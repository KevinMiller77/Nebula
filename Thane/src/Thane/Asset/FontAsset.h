#pragma once

#include <cstdint>
#include <filesystem>
#include <vector>

#include <Asset/Asset.h>
#include <Core/Ref.h>
#include <Graphics/Font.h>

namespace Thane {
    // Holds a full copy of a font file (ttf, otf), so the original isn't needed again
    class FontAsset : public Asset {
    public:
        static constexpr const char* TypeName = "Font";
        const char* GetTypeName() const override { return TypeName; }

        // Import again to bring in a changed font. The ID stays the same
        bool Import(const std::filesystem::path& font);

        // Draws its letters on the first call. The default font if this one is empty
        const Ref<Font>& GetFont();

        void Serialize(YAML::Node& data) const override {}
        bool Deserialize(const YAML::Node& data, uint32_t version) override { return true; }

        void SerializeChunks(std::vector<BinaryAssetChunk>& chunks) const override;
        bool DeserializeChunks(std::vector<BinaryAssetChunk> chunks, uint32_t version) override;

    private:
        std::vector<uint8_t> m_File;
        Ref<Font> m_Font;
    };
}
