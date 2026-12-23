#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include <Asset/BinaryAssetChunk.h>
#include <Utils/GUID.h>

namespace YAML {
    class Node;
}

namespace Thane {
    // Content that can be saved to a file and referred to by ID.
    // Each type also needs a default constructor and `static constexpr const char* TypeName`
    class Asset {
    public:
        Asset() = default;
        virtual ~Asset() = default;

        Asset(const Asset&) = delete;
        Asset& operator=(const Asset&) = delete;

        virtual const char* GetTypeName() const = 0;
        // Goes up when the saved fields change. Deserialize gets the version the file was saved with
        virtual uint32_t GetTypeVersion() const { return 1; }

        virtual void Serialize(YAML::Node& data) const = 0;
        // May let YAML exceptions through, such as for a missing field
        virtual bool Deserialize(const YAML::Node& data, uint32_t version) = 0;

        // For raw bytes, such as pixels. Adding any makes the saved file binary
        virtual void SerializeChunks(std::vector<BinaryAssetChunk>& chunks) const {}
        // Called after Deserialize, also when the file has no chunks
        virtual bool DeserializeChunks(std::vector<BinaryAssetChunk> chunks, uint32_t version) { return true; }

        const GUID& GetID() const { return m_ID; }

        // Optional. The name game code loads this asset by
        const std::string& GetCodeName() const { return m_CodeName; }
        void SetCodeName(const std::string& name);

        // Changed since it was last saved or loaded
        bool IsDirty() const { return m_Dirty; }
        void MarkDirty() { m_Dirty = true; }

    private:
        GUID m_ID = GUID::Generate();
        std::string m_CodeName;
        bool m_Dirty = true;

        friend class AssetFile;
    };
}
