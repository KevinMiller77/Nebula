#include "CopiedFileAsset.h"

#include <Utils/FileIO.h>
#include <Utils/Logging.h>

namespace Thane {
    static constexpr char s_FileChunk[] = "File";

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

        m_File = std::move(file);
        OnFileChanged();
        MarkDirty();

        return true;
    }

    void CopiedFileAsset::SerializeChunks(std::vector<BinaryAssetChunk>& chunks) const {
        chunks.push_back({ s_FileChunk, m_File });
    }

    bool CopiedFileAsset::DeserializeChunks(std::vector<BinaryAssetChunk> chunks, uint32_t version) {
        for (BinaryAssetChunk& chunk : chunks) {
            if (chunk.Name == s_FileChunk)
                m_File = std::move(chunk.Data);
        }

        return !m_File.empty();
    }
}
