#pragma once

#include <cstdint>
#include <filesystem>
#include <vector>

#include <Asset/Asset.h>
#include <Core/Ref.h>
#include <Graphics/Texture.h>

namespace Thane {
    // Holds a full copy of a picture file (png, jpg, tga), so the original isn't needed again
    class TextureAsset : public Asset {
    public:
        static constexpr const char* TypeName = "Texture";
        const char* GetTypeName() const override { return TypeName; }

        // Import again to bring in a changed picture. The ID stays the same
        bool Import(const std::filesystem::path& picture);

        // Goes to the graphics card on the first call
        const Ref<Texture2D>& GetTexture();

        void Serialize(YAML::Node& data) const override {}
        bool Deserialize(const YAML::Node& data, uint32_t version) override { return true; }

        void SerializeChunks(std::vector<BinaryAssetChunk>& chunks) const override;
        bool DeserializeChunks(std::vector<BinaryAssetChunk> chunks, uint32_t version) override;

    private:
        std::vector<uint8_t> m_Picture;
        Ref<Texture2D> m_Texture;
    };
}
