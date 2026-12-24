#include "CopiedFileAsset.h"

#include <Core/ThaneCommon.h>
#include <Utils/FileIO.h>
#include <Utils/Logging.h>

namespace Thane {
    StrKey( File );

    bool CopiedFileAsset::Import(const std::filesystem::path& source) {
        std::vector<uint8_t> file;
        if (!LoadFile(source, file))
            return false;

        if (!file.empty() && file == m_File)
            return true;

        if (!CanUse(file)) {
            LOG_ERR("[Asset] %s can't be used as a %s\n", source.u8string().c_str(), GetTypeName());
            return false;
        }

        SetFile(std::move(file));

        return true;
    }

    void CopiedFileAsset::SetFile(std::vector<uint8_t> file) {
        m_File = std::move(file);
        OnFileChanged();
        MarkDirty();
    }

    void CopiedFileAsset::SerializeChunks(std::vector<BinaryAssetChunk>& chunks) const {
        chunks.push_back({ StrKey::File, m_File });
    }

    bool CopiedFileAsset::DeserializeChunks(std::vector<BinaryAssetChunk> chunks, uint32_t version) {
        for (BinaryAssetChunk& chunk : chunks) {
            if (chunk.Name == StrKey::File)
                m_File = std::move(chunk.Data);
        }

        return !m_File.empty();
    }
}
