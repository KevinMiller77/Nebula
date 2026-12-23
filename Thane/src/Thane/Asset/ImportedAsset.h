#pragma once

#include <cstdint>
#include <filesystem>
#include <vector>

#include <Asset/Asset.h>

namespace Thane {
    class ImportedAsset : public Asset {
    public:
        bool Import(const std::filesystem::path& source);

        void Serialize(YAML::Node& data) const override {}
        bool Deserialize(const YAML::Node& data, uint32_t version) override { return true; }

        void SerializeChunks(std::vector<BinaryAssetChunk>& chunks) const override;
        bool DeserializeChunks(std::vector<BinaryAssetChunk> chunks, uint32_t version) override;

    protected:
        virtual bool CanUse(const std::vector<uint8_t>& file) const = 0;
        virtual void OnFileChanged() = 0;

        const std::vector<uint8_t>& GetFile() const { return m_File; }

    private:
        std::vector<uint8_t> m_File;
    };
}
