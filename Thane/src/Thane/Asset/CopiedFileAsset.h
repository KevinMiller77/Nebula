#pragma once

#include <cstdint>
#include <vector>

#include <Asset/ImportedAsset.h>

namespace Thane {
    class CopiedFileAsset : public ImportedAsset {
    public:
        bool Import(const std::filesystem::path& source) override;

        void Serialize(YAML::Node& data) const override {}
        bool Deserialize(const YAML::Node& data, uint32_t version) override { return true; }

        void SerializeChunks(std::vector<BinaryAssetChunk>& chunks) const override;
        bool DeserializeChunks(std::vector<BinaryAssetChunk> chunks, uint32_t version) override;

        void SetFile(std::vector<uint8_t> file);
        const std::vector<uint8_t>& GetFile() const { return m_File; }

    protected:
        virtual bool CanUse(const std::vector<uint8_t>& file) const = 0;
        virtual void OnFileChanged() = 0;

    private:
        std::vector<uint8_t> m_File;
    };
}
